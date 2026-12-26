// Riverfold: trees of the south, the north in snow, and the toy world.
#include "kit.h"

namespace rv::art {

namespace {

void Beech(Shape &s)
{
	Random r(601);
	const Paint bark = Made(Surface::Wood, 0x9A9184, .85);
	const V3 trunk[] = {{0, 0, -.5}, {.02, 0, .4}, {.05, .05, 1.8}, {.02, .03, 3.4}, {.05, 0, 5.2}, {0, 0, 7.2}};
	Trunk(s, trunk, .36, .12, 7, bark, r);
	std::vector<Lobe> lobes{{{0, 0, 8.9}, {1.05, 1.05, 1.0}}};
	for (int ring = 0; ring < 3; ring++) for (int i = 0; i < 5; i++) {
		const double a = i * 2 * Pi / 5 + ring * .63 + r.Around(.2), q = (ring == 0 ? 1.35 : ring == 1 ? 1.45 : .95) * r.In(.9, 1.1), z = 4.2 + ring * 1.65 + r.Around(.25), size = r.In(.95, 1.2) - ring * .06;
		lobes.push_back({{q * std::cos(a), q * std::sin(a), z}, {size, size, size * .85}});
	}
	for (int i = 0; i < 12; i++) { const Lobe on = lobes[1 + i]; const double a = std::atan2(on.c.y, on.c.x) + r.Around(.8), size = r.In(.45, .65); lobes.push_back({on.c + V3{on.r.x * std::cos(a) * .85, on.r.y * std::sin(a) * .85, on.r.z * r.In(-.2, .7)}, {size, size, size * .8}}); }
	std::vector<V3> forks;
	for (size_t i = 0; i < lobes.size(); i++) {
		const V3 to = lobes[i].c - V3{0, 0, lobes[i].r.z * .4};
		const int from = lobes[i].c.z < 5 ? 2 : lobes[i].c.z < 7 ? 3 : 4;
		if (i < 16) Branch(s, trunk[from], to, .10, .04, .16, 7, bark, r); else Branch(s, forks[i - 15], to, .045, .02, .08, 5, bark, r);
		forks.push_back(to);
	}
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x35612F, .8), Made(Surface::Leaf, 0x558F35, .7), Made(Surface::Leaf, 0x94BF4A, .68), 3.2, 9.6, .20, .13, .44, 25}, bark, r);
}

/** Leaf of a palm: a bent rib with narrow leaves on both sides. */
void Frond(Shape &s, V3 from, double a, double rise, double length, const Paint &p, Random &r)
{
	const V3 out{std::cos(a), std::sin(a), 0}, side{-std::sin(a), std::cos(a), 0};
	auto on = [&](double t) { return from + out * (length * (t - .12 * t * t)) + V3{0, 0, length * (rise * t - (.62 + rise * .55) * t * t)}; };
	V3 path[7];
	for (int i = 0; i < 7; i++) path[i] = on(i / 6.0);
	s.Tube(path, .035, .008, 5, Made(Surface::Leaf, 0xA7B055, .7));
	constexpr int PAIRS = 24;
	for (int i = 2; i < PAIRS; i++) for (double k : {-1.0, 1.0}) {
		const double t = (i + .5 + k * .2) / PAIRS, l = length * .30 * std::sin(Pi * std::pow(t, .62)) + .08;
		const V3 along = Norm(on(t + .02) - on(t - .02)), up = Norm(Cross(along, side));
		const double drop = r.In(.25, .5);
		Leaf(s, on(t), Norm(side * k + along * .55 - V3{0, 0, drop}), up.z < 0 ? -up : up, l, .085, Vary(p, r, .12));
	}
}

void Palm(Shape &s)
{
	Random r(607);
	const Paint bark = Made(Surface::Wood, 0xA5845F, .95);
	V3 path[24];
	for (int i = 0; i < 24; i++) { const double t = i / 23.0; path[i] = {1.35 * t * t, .15 * std::sin(t * 3), -.4 + 7.2 * t}; }
	/* Rings where old leaves were. */
	for (int i = 0; i + 1 < 24; i++) for (int k = 0; k < 2; k++) {
		const double t = (i + k * .5) / 23, q = .21 - .09 * t + (t < .12 ? .10 * (1 - t / .12) : 0);
		s.Bar(Mix(path[i], path[i + 1], k * .5), Mix(path[i], path[i + 1], k * .5 + .56), q * .92, q * 1.10, 12, Vary(bark, r, .10));
	}
	const V3 top = path[23];
	s.Blob(top + V3{0, 0, .05}, {.20, .20, .28}, 10, Made(Surface::Wood, 0x8A9A4E, .85));
	const Paint green = Made(Surface::Leaf, 0x5E9A3A, .6), old = Made(Surface::Leaf, 0x93A548, .7);
	for (int i = 0; i < 19; i++) {
		const double rise = i < 6 ? 1.25 : i < 13 ? .70 : .12, a = i * 2.399963 + r.Around(.15), l = r.In(2.4, 3.0) * (i < 6 ? .85 : 1);
		Frond(s, top + V3{.08 * std::cos(a), .08 * std::sin(a), .12}, a, rise, l, i < 13 ? green : old, r);
	}
	for (int i = 0; i < 6; i++) { const double a = i * 1.05 + .3; s.Blob(top + V3{.26 * std::cos(a), .26 * std::sin(a), -.14 - i % 2 * .10}, {.13, .13, .15}, 10, Vary(Made(Surface::Wood, i % 3 == 0 ? 0xB9A04A : 0x7A5232, .7), r, .12)); }
}

void Acacia(Shape &s)
{
	Random r(613);
	const Paint bark = Made(Surface::Wood, 0x7D6149, .95);
	const V3 trunk[] = {{0, 0, -.4}, {.03, 0, .3}, {.16, .05, 1.1}, {.10, .16, 1.9}};
	Trunk(s, trunk, .30, .20, 5, bark, r);
	/* Wide and flat, in layers like an umbrella. */
	std::vector<Lobe> lobes;
	for (int i = 0; i < 13; i++) {
		const double a = i * 2.399963, q = i == 0 ? 0 : 2.75 * std::sqrt((i + .3) / 13), size = r.In(.95, 1.25), z = 5.3 - .10 * q * q + r.Around(.12);
		lobes.push_back({{.1 + q * std::cos(a), .15 + q * std::sin(a), z}, {size, size, .30}});
	}
	lobes.push_back({{-1.5, 1.6, 3.9}, {.9, .75, .24}});
	lobes.push_back({{1.7, -1.2, 3.8}, {.85, .8, .24}});
	std::vector<V3> forks;
	V3 arms[5];
	for (int i = 0; i < 5; i++) { const double a = i * 1.257 + .3; arms[i] = {.1 + 1.15 * std::cos(a), .15 + 1.15 * std::sin(a), 3.7 + r.Around(.2)}; Branch(s, trunk[3] - V3{0, 0, .08}, arms[i], .13, .07, .16, 8, bark, r); }
	for (const Lobe &q : lobes) {
		int near = 0;
		for (int i = 1; i < 5; i++) if (Len(arms[i] - q.c) < Len(arms[near] - q.c)) near = i;
		const V3 to = q.c - V3{0, 0, .18};
		Branch(s, arms[near], to, .06, .025, .10, 6, bark, r);
		forks.push_back(to);
	}
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x4F6B31, .8), Made(Surface::Leaf, 0x7C9440, .75), Made(Surface::Leaf, 0xB3B557, .72), 3.6, 5.8, .165, .08, .38, 24}, bark, r);
}

/** Column with ribs along a path. */
void Ribbed(Shape &s, std::span<const V3> path, double radius, int ribs, const Paint &paint, Random &r)
{
	const int n = static_cast<int>(path.size()), sides = ribs * 4;
	std::vector<V3> p(n * sides), out(n * sides);
	V3 u{1, 0, 0};
	for (int i = 0; i < n; i++) {
		const V3 d = Norm(path[std::min(i + 1, n - 1)] - path[std::max(i - 1, 0)]);
		u = Norm(u - d * Dot(u, d));
		const V3 v = Cross(d, u);
		for (int k = 0; k < sides; k++) {
			const double a = 2 * Pi * k / sides, q = radius * (1 + .13 * std::cos(a * ribs));
			out[i * sides + k] = Norm(u * (std::cos(a) + .5 * std::sin(a * ribs) * -std::sin(a)) + v * (std::sin(a) + .5 * std::sin(a * ribs) * std::cos(a)));
			p[i * sides + k] = path[i] + (u * std::cos(a) + v * std::sin(a)) * q;
			/* Spines on the ribs. */
			if (k % 4 == 0 && i > 0 && i + 1 < n) for (int m = 0; m < 3; m++) {
				const double x = r.Around(.7), y = r.Around(.7);
				const V3 way = Norm(out[i * sides + k] + v * x + d * y), at = p[i * sides + k];
				Leaf(s, at, way, d, .085, .012, Made(Surface::Leaf, 0xF4E9C6, .7));
			}
		}
	}
	for (int i = 0; i + 1 < n; i++) for (int k = 0; k < sides; k++) {
		const int a = i * sides + k, b = i * sides + (k + 1) % sides;
		s.Quad({p[a], p[b], p[b + sides], p[a + sides]}, {out[a], out[b], out[b + sides], out[a + sides]}, k % 4 == 1 || k % 4 == 2 ? paint.Times(.72) : paint);
	}
	const V3 d = Norm(path[n - 1] - path[n - 2]);
	/* Round top. */
	const V3 v = Cross(d, u);
	auto cap = [&](double a, double t) { const double q = radius * (1 + .13 * std::cos(a * ribs) * std::cos(t)) * std::cos(t); return path[n - 1] + (u * std::cos(a) + v * std::sin(a)) * q + d * (radius * 1.05 * std::sin(t)); };
	for (int row = 0; row < 5; row++) for (int k = 0; k < sides; k++) {
		const double a = 2 * Pi * k / sides, b = 2 * Pi * (k + 1) / sides, t0 = Pi / 2 * row / 5, t1 = Pi / 2 * (row + 1) / 5;
		auto way = [&](double x, double t) { return Norm((u * std::cos(x) + v * std::sin(x)) * std::cos(t) + d * std::sin(t)); };
		s.Quad({cap(a, t0), cap(b, t0), cap(b, t1), cap(a, t1)}, {way(a, t0), way(b, t0), way(b, t1), way(a, t1)}, k % 4 == 1 || k % 4 == 2 ? paint.Times(.78) : paint);
	}
}

void Cactus(Shape &s)
{
	Random r(617);
	const Paint green = Made(Surface::Plain, 0x5F9452, .7);
	auto column = [&](std::initializer_list<V3> marks, double radius, int ribs) { // Soft bends through a few places.
		const std::vector<V3> m(marks);
		std::vector<V3> path;
		const int n = static_cast<int>(m.size());
		for (int i = 0; i + 1 < n; i++) for (int k = 0; k < 7; k++) {
			const double t = k / 7.0;
			const V3 a = m[std::max(i - 1, 0)], b = m[i], c = m[i + 1], d = m[std::min(i + 2, n - 1)];
			path.push_back(b + (c - a) * (.5 * t) + (a * 2 - b * 5 + c * 4 - d) * (.5 * t * t) + (b * 3 - a - c * 3 + d) * (.5 * t * t * t));
		}
		path.push_back(m[n - 1]);
		Ribbed(s, path, radius, ribs, Vary(green, r, .06), r);
		for (int i = 0; i < 4; i++) { const double a = i * 1.7 + .4; Bloom(s, m[n - 1] + V3{.55 * radius * std::cos(a), .55 * radius * std::sin(a), radius * .92}, Norm({std::cos(a) * .6, std::sin(a) * .6, 1}), .085, Vary(Made(Surface::Leaf, i % 2 == 0 ? 0xF06A8A : 0xFFF1D6, .6), r, .08)); }
	};
	column({{0, 0, -.3}, {0, 0, 1.4}, {.03, 0, 3.0}, {0, .02, 4.5}}, .30, 11);
	column({{0, .1, 1.7}, {0, .62, 1.78}, {.02, .86, 2.25}, {0, .88, 3.45}}, .19, 9);
	column({{0, -.1, 1.25}, {.05, -.60, 1.30}, {.06, -.84, 1.72}, {.03, -.86, 2.6}}, .18, 9);
	column({{.1, 0, 2.3}, {.50, .04, 2.36}, {.68, .05, 2.72}, {.68, .03, 3.3}}, .15, 8);
	for (int i = 0; i < 5; i++) { const double a = i * 2.4 + .8, q = r.In(.5, .8), k = r.In(.09, .17); s.Blob({q * std::cos(a), q * std::sin(a), k * .35}, {k * 1.3, k, k * .8}, 9, Vary(Made(Surface::Stone, 0xC79E72, .95), r, .1)); }
}

void Jungle(Shape &s)
{
	Random r(619);
	const Paint bark = Made(Surface::Wood, 0x8C7A62, .95), vine = Made(Surface::Wood, 0x5E6B3A, .9);
	const V3 trunk[] = {{0, 0, -.5}, {0, 0, .5}, {.05, .05, 3}, {-.05, .05, 5.6}, {0, 0, 7.6}};
	s.Tube(trunk, .36, .20, 14, bark);
	/* Roots like walls. */
	for (int i = 0; i < 7; i++) {
		const double a = i * 2 * Pi / 7 + r.Around(.2), l = r.In(1.0, 1.45), high = r.In(1.5, 2.3);
		const Placed placed(s, s.at.Turned(a + Pi / 2));
		const V3 wall[] = {{0, .15, -.3}, {0, .15, high}, {0, .34, high * .52}, {0, l * .62, high * .2}, {0, l, -.02}, {0, l, -.3}};
		/* It is hollow, so in convex parts. */
		for (int k = 1; k + 1 < 5; k++) { const V3 part[] = {wall[0], wall[k + 1], wall[k]}; s.Plate(part, -.055, .055, Vary(bark, r, .05)); }
		const V3 last[] = {wall[0], wall[5], wall[4]};
		s.Plate(last, -.055, .055, bark);
	}
	std::vector<Lobe> lobes{{{0, 0, 9.0}, {1.6, 1.6, .9}}};
	for (int i = 0; i < 8; i++) { const double a = i * Pi / 4 + r.Around(.2), q = r.In(1.8, 2.5), z = i % 2 == 0 ? 8.2 : 7.0, size = r.In(1.1, 1.4); lobes.push_back({{q * std::cos(a), q * std::sin(a), z}, {size, size, size * .55}}); }
	for (int i = 0; i < 3; i++) { const double a = i * 2.1 + .5; lobes.push_back({{1.25 * std::cos(a), 1.25 * std::sin(a), 5.2 + i * .35}, {.8, .8, .42}}); }
	std::vector<V3> forks;
	for (const Lobe &q : lobes) { const V3 to = q.c - V3{0, 0, q.r.z * .5}; Branch(s, trunk[q.c.z < 6.2 ? 2 : q.c.z < 7.5 ? 3 : 4] - V3{0, 0, .1}, to, .12, .05, .25, 8, bark, r); forks.push_back(to); }
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x1F5A32, .7), Made(Surface::Leaf, 0x2F8A3C, .55), Made(Surface::Leaf, 0x7DBB3E, .55), 5, 9.8, .34, .17, .50, 24}, bark, r);
	/* Hanging vines with leaves and some flowers. */
	for (int i = 0; i < 16; i++) {
		const Lobe &on = lobes[1 + i % 8];
		const double a = i * 2.4, q = on.r.x * .75, l = r.In(1.8, 4.6), sway = r.Around(.3);
		const V3 top = on.c + V3{q * std::cos(a), q * std::sin(a), -.2};
		V3 path[6];
		for (int k = 0; k < 6; k++) { const double t = k / 5.0; path[k] = top + V3{sway * std::sin(t * 3), sway * std::cos(t * 2) - sway, -l * t}; }
		s.Tube(path, .020, .010, 5, vine);
		for (int k = 0; k < static_cast<int>(l * 9); k++) {
			const double u = r.In(0, 4.99), x = r.Around(1), y = r.Around(1);
			const int m = static_cast<int>(u);
			const V3 at = Mix(path[m], path[m + 1], u - m);
			Leaf(s, at, Norm({x, y, -.8}), Norm({x, y, 1}), r.In(.14, .22), .10, Vary(Made(Surface::Leaf, 0x4F9A3E, .6), r, .2));
			if (r.Chance(.10)) Bloom(s, at + Norm({x, y, 0}) * .06, Norm({x, y, .2}), .07, Vary(Made(Surface::Leaf, i % 2 == 0 ? 0xF0553A : 0xF3B4D4, .6), r, .1));
		}
	}
}

void Lolly(Shape &s)
{
	/* A ball of candy on a stick, with a swirl from pole to pole. */
	const Paint colours[] = {Made(Surface::Plain, 0xF0506E, .22), Made(Surface::Plain, 0xFFF6E8, .22), Made(Surface::Plain, 0xF9A83A, .22), Made(Surface::Plain, 0xFFF6E8, .22)};
	const Paint stick = Made(Surface::Plain, 0xFFF8EC, .5), stripe = Made(Surface::Plain, 0xE8485F, .4);
	s.Lathe({0, 0, -.4}, {{.42, 0}, {.42, .42}, {.34, .52}, {.13, .60}}, 20, Made(Surface::Plain, 0x8ED06C, .5));
	for (int i = 0; i < 26; i++) for (int k = 0; k < 16; k++) { // A stick with a stripe around it.
		const double z0 = .15 + i * .15, z1 = z0 + .15, a = 2 * Pi * k / 16, b = 2 * Pi * (k + 1) / 16, w = .17;
		auto on = [&](double t, double z) { return V3{.12 * std::cos(t + z * w), .12 * std::sin(t + z * w), z}; };
		auto way = [&](double t) { return V3{std::cos(t), std::sin(t), 0}; };
		s.Quad({on(a, z0), on(b, z0), on(b, z1), on(a, z1)}, {way(a + z0 * w), way(b + z0 * w), way(b + z1 * w), way(a + z1 * w)}, (k + i) / 4 % 2 == 0 ? stripe : stick);
	}
	constexpr int SIDES = 64, ROWS = 32;
	constexpr double R = 1.75;
	const V3 c{0, 0, 5.4};
	for (int row = 0; row < ROWS; row++) for (int i = 0; i < SIDES; i++) {
		auto way = [&](int y, int x) { const double b = Pi * y / ROWS - Pi / 2, a = 2 * Pi * x / SIDES + 1.9 * b; return V3{std::cos(b) * std::cos(a), std::cos(b) * std::sin(a), std::sin(b)}; };
		/* Bands bulge a little, like twisted sugar. */
		auto on = [&](int y, int x) { const V3 d = way(y, x); const double t = (x % 8) / 8.0; return c + d * (R * (1 + .022 * std::sin(Pi * t) * std::cos(Pi * y / ROWS - Pi / 2))); };
		s.Quad({on(row, i), on(row, i + 1), on(row + 1, i + 1), on(row + 1, i)}, {way(row, i), way(row, i + 1), way(row + 1, i + 1), way(row + 1, i)}, colours[i / 8 % 4]);
	}
	/* A bow. */
	const Paint ribbon = Made(Surface::Cloth, 0x54B7C9, .6);
	s.Lathe({0, 0, 3.32}, {{.15, 0}, {.19, .06}, {.19, .22}, {.15, .28}}, 16, ribbon);
	for (double k : {-1.0, 1.0}) {
		std::vector<V3> loop;
		for (int i = 0; i <= 16; i++) { const double a = 2 * Pi * i / 16; loop.push_back({.24, k * (.42 - .36 * std::cos(a)), 3.52 + .15 * std::sin(a) + .05 * std::cos(a)}); }
		const V3 tail[] = {{.18, k * .04, 3.44}, {.26, k * .18, 3.15}, {.24, k * .32, 2.84}};
		s.Tube(loop, .058, .058, 8, ribbon);
		s.Tube(tail, .07, .05, 8, ribbon);
	}
	s.Blob({.24, 0, 3.46}, {.11, .13, .13}, 12, ribbon.Times(.85));
}

void Cone(Shape &s)
{
	/* Wooden rings on a peg, as for small children, with a star. */
	constexpr uint32_t RINGS[] = {0x4FA35C, 0x3E8FC4, 0xF2C230, 0xE8564A, 0x9A6CC4, 0x4FA35C, 0x3E8FC4, 0xF2C230};
	s.Lathe({0, 0, -.4}, {{.20, 0}, {.20, 1.5}}, 14, colour::Pine);
	double z = 1.0;
	for (int i = 0; i < 8; i++) {
		const double q = 2.05 - i * .235, high = .86 - i * .035, e = high / 2;
		s.Lathe({0, 0, z}, {{0, 0}, {q - e * .8, 0}, {q - e * .35, e * .13}, {q - e * .08, e * .5}, {q, e}, {q - e * .08, e * 1.5}, {q - e * .35, e * 1.87}, {q - e * .8, high}, {0, high}}, 40, Made(Surface::Plain, RINGS[i], .32));
		/* Dots of paint. */
		const int dots = 14 - i;
		for (int k = 0; k < dots; k++) { const double a = 2 * Pi * k / dots + i * .3; s.Blob({(q - .015) * std::cos(a), (q - .015) * std::sin(a), z + e}, {.03 + .06 * std::abs(std::sin(a)), .03 + .06 * std::abs(std::cos(a)), .09}, 10, Made(Surface::Plain, 0xFFF8EC, .35)); }
		z += high - .01;
	}
	const Paint gold = Made(Surface::Plain, 0xFFD24A, .28);
	for (int i = 0; i < 5; i++) { // Star, thick in the middle.
		const double a = Pi / 2 + i * 2 * Pi / 5;
		auto at = [&](double t, double q) { return V3{0, q * std::cos(t), z + .50 + q * std::sin(t)}; };
		for (double k : {-1.0, 1.0}) {
			const V3 m{k * .16, 0, z + .50}, tip = at(a, .62), l = at(a + Pi / 5, .27), n = at(a - Pi / 5, .27);
			if (k > 0) { s.Tri(m, tip, l, gold); s.Tri(m, n, tip, gold); } else { s.Tri(m, l, tip, gold); s.Tri(m, tip, n, gold); }
		}
	}
}

/** Snow on whatever looks up, and a bit of frost on the rest. */
void Snow(Shape &s, double thick)
{
	Random r(631);
	const Paint snow = Made(Surface::Leaf, 0xF6F9FF, .75);
	for (Triangle &t : s.triangles) {
		const double up = (t.n[0].z + t.n[1].z + t.n[2].z) / 3, dust = r.Around(.22);
		double white = std::clamp((up - .62 + thick + dust) * 2.6, 0.0, 1.0);
		if (t.paint.surface != Surface::Leaf && white < .5) white = 0;
		t.paint.rgb = Mix(t.paint.rgb, snow.rgb, std::max(white, t.paint.surface == Surface::Leaf ? .10 : 0));
	}
}

} // namespace

void MakeFarTree(Shape &s, int index)
{
	switch (index) {
		case piece::BEECH: Beech(s); break;
		case piece::PALM: Palm(s); break;
		case piece::ACACIA: Acacia(s); break;
		case piece::CACTUS: Cactus(s); break;
		case piece::JUNGLE: Jungle(s); break;
		case piece::LOLLY: Lolly(s); break;
		case piece::CONE: Cone(s); break;
		case piece::SPRUCE_SNOW: MakeTree(s, piece::SPRUCE); Snow(s, .10); break;
		case piece::PINE_SNOW: MakeTree(s, piece::PINE); Snow(s, .32); break;
		case piece::BIRCH_SNOW: MakeTree(s, piece::BIRCH); Snow(s, .05); break;
		case piece::WILLOW_SNOW: MakeTree(s, piece::WILLOW); Snow(s, .25); break;
		case piece::HAZEL_SNOW: MakeNature(s, piece::HAZEL); Snow(s, .25); break;
		default: // What is left without leaves.
			MakeTree(s, index == piece::BARE ? piece::OAK : piece::SPRUCE);
			std::erase_if(s.triangles, [](const Triangle &t) { return t.paint.surface == Surface::Leaf; });
			for (Triangle &t : s.triangles) t.paint.rgb = Mix(t.paint.rgb, Rgb(0xA39A8C), .45);
			break;
	}
}

} // namespace rv::art
