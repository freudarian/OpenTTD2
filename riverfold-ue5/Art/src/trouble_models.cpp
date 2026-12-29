// Riverfold: pieces for rare events. All designs are our own, and nothing carries a sign of a real country or company.
#include "plane_kit.h"
#include "rvart/trouble.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Canvas = Made(Surface::Cloth, 0xF1E3C2, .8), Dyed = Made(Surface::Cloth, 0xFFFFFF, .75, true), Varnish = Made(Surface::Wood, 0xA5642F, .45), Rope = Made(Surface::Cloth, 0xB79F73, .95), Tin = Made(Surface::Metal, 0xB9C0C2, .35), Rust = Made(Surface::Metal, 0x7A6A5C, .7);
constexpr double SHIP_R = 7, SHIP_Z = 10.1, NOSE = 32, END = -32;

/** Radius of the airship at x. */
double Around(double x)
{
	const double middle = 7, t = x > middle ? (x - middle) / (NOSE - middle) : (middle - x) / (middle - END);
	return SHIP_R * std::pow(std::max(0.0, 1 - std::pow(t, x > middle ? 2.1 : 2.0)), x > middle ? .5 : .78);
}

/** Cabin below it, with its floor at .5 and its keel at 0. */
void Gondola(Shape &s)
{
	Hull h;
	h.levels = {{0, 4.6, -4.4, .55, .4}, {.35, 5.6, -5.2, 1.05, .8}, {.8, 6.0, -5.5, 1.3, .95}, {1.45, 6.1, -5.6, 1.36, 1.0}, {2.75, 5.9, -5.5, 1.32, .95}, {3.0, 5.7, -5.3, 1.2, .9}};
	h.Skin(s, [](double z) { return z < 1.35 ? Varnish : Canvas; });
	h.Band(s, 1.32, 1.46, .035, Brass); h.Band(s, .74, .82, .03, Brass);
	for (double k : {1.0, -1.0}) for (int i = 0; i < 6; i++) { const double x = -4.3 + i * 1.42; if (i == 1) h.Side(s, k, x, x + .85, .85, 2.62, .12, .03, Varnish); else h.Window(s, k, x, x + 1.05, 1.62, 2.55, .2, Brass); }
	for (int i = 0; i < 3; i++) h.EndWindow(s, false, -1.4 + i * .97, -.55 + i * .97, 1.62, 2.55, .15, Brass);
	RoundLamp(s, {6.02, 0, 1.05}, .2, .14, Brass, Light);
	/* A rail with ropes that hang down. */
	Random r(3);
	for (double k : {1.0, -1.0}) for (int i = 0; i < 4; i++) { const double x = 3.9 - i * 2.4; std::vector<V3> line{{x, k * 1.33, 1.2}, {x + .35, k * 1.46, .72}, {x + .75, k * 1.46, .62}, {x + 1.15, k * 1.46, .72}, {x + 1.5, k * 1.33, 1.2}}; s.Tube(line, .025, .025, 7, Rope); }
}

void Airship(Shape &s)
{
	/* Its keel is at z = 0. Sixteen strips of cloth, each a bit round. */
	constexpr int GORES = 16, IN = 4, N = GORES * IN, M = 72;
	auto at = [](int i, int k, double out) {
		const double a = 2 * Pi * k / N + Pi / GORES, t = static_cast<double>(i) / M, x = (NOSE + END) / 2 + (NOSE - END) / 2 * std::cos(Pi * t);
		const double bulge = 1 + .012 * std::sin(Pi * static_cast<double>(((k % IN) + IN) % IN) / IN), q = Around(x) * bulge + out;
		return V3{x, -q * std::cos(a), SHIP_Z + q * std::sin(a)};
	};
	auto normal = [&](int i, int k) { const V3 u = at(std::min(i + 1, M), k, 0) - at(std::max(i - 1, 0), k, 0), v = at(i, k + 1, 0) - at(i, k - 1, 0); const V3 n = Cross(u, v); return Len(n) > 1e-9 ? Norm(n) : V3{i == 0 ? 1.0 : -1.0, 0, 0}; };
	Random r(11);
	std::vector<double> age; for (int g = 0; g < GORES * 12; g++) age.push_back(1 + r.Around(.035));
	for (int i = 0; i < M; i++) for (int k = 0; k < N; k++) {
		const double x = at(i, k, 0).x;
		const int gore = k / IN, ring = i / 6;
		const bool dyed = gore == 0 || gore == GORES / 2 - 1 || (x < -19 && gore % 2 == 0) || (x > 25);
		const Paint p = (dyed ? Dyed : Canvas).Times(age[gore * 12 + ring]);
		const V3 q[4] = {at(i, k, 0), at(i + 1, k, 0), at(i + 1, k + 1, 0), at(i, k + 1, 0)}, flat = Norm(Cross(q[2] - q[0], q[3] - q[1]));
		V3 n[4] = {normal(i, k), normal(i + 1, k), normal(i + 1, k + 1), normal(i, k + 1)};
		for (V3 &v : n) if (Dot(v, flat) < .1) v = flat;
		if (i == 0) s.Tri(q[0], q[1], q[2], n[0], n[1], n[2], p); else if (i == M - 1) s.Tri(q[0], q[1], q[3], n[0], n[1], n[3], p); else s.Quad(q, n, p);
	}
	/* Rings below the cloth can be seen a little, as raised seams. */
	for (double x : {22.0, 14.0, 6.0, -2.0, -10.0, -18.0}) { const Placed p(s, FaceForward(s.at.Moved({x, 0, SHIP_Z}))); const double q = Around(x) * 1.012; s.Lathe({0, 0, 0}, {{q - .06, -.10}, {q + .03, -.06}, {q + .03, .06}, {q - .06, .10}}, 96, Made(Surface::Cloth, 0xD9C7A0, .85)); }
	{ const Placed p(s, FaceForward(s.at.Moved({NOSE - .9, 0, SHIP_Z}))); s.Lathe({0, 0, 0}, {{1.85, -.35}, {1.75, -.02}, {1.2, .62}, {.5, .98}, {.22, 1.05}, {.2, 1.5}, {0, 1.55}}, 40, Brass); }
	/* Four fins, with rudders in the other cloth. */
	for (int i = 0; i < 4; i++) {
		const double a = i * Pi / 2, c = std::cos(a), d = std::sin(a);
		auto p = [&](double x, double out) { return V3{x, c * out, SHIP_Z + d * out}; };
		const V3 up{0, -d, c};
		const Slice fin[] = {{p(-17, 4.0), 11.5, .34}, {p(-20.5, 7.2), 8.6, .28}, {p(-22.6, 8.3), 6.2, .16}};
		Wing(s, fin, up, Canvas, Canvas, Brass, Brass);
		const Slice rudder[] = {{p(-28.6, 3.0), 3.2, .22}, {p(-29.2, 7.4), 2.6, .20}, {p(-29.4, 8.1), 1.6, .10}};
		Wing(s, rudder, up, Dyed, Dyed, Brass, Brass);
		if (i % 2 == 0) { s.Bar(p(-22.5, 7.4), p(-24, 1) + up * 5.0, .025, .025, 6, Iron); s.Bar(p(-22.5, 7.4), p(-24, 1) - up * 5.0, .025, .025, 6, Iron); }
	}
	Gondola(s);
	/* Cables from the cabin, and two engines on arms. */
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < 5; i++) { const double x = 4.8 - i * 2.4; s.Bar({x, k * 1.15, 2.9}, {x + (i - 2) * -.7, k * 2.7, SHIP_Z - 6.35}, .03, .03, 7, Iron); }
		s.Bar({1.0, k * .85, 2.85}, {1.0, k * .85, 3.75}, .10, .10, 10, Brass); s.Bar({-3.0, k * .85, 2.85}, {-3.0, k * .85, 3.75}, .10, .10, 10, Brass);
		Nacelle(s, {-7.6, k * 4.3, 3.1}, .62, 3.0, Dyed, true);
		s.Bar({-8.9, k * 4.3, 3.2}, {-8.9, k * 3.4, SHIP_Z - 5.7}, .09, .09, 10, Brass); s.Bar({-8.9, k * 4.3, 3.2}, {-4.6, k * 1.2, 2.4}, .07, .07, 10, Brass);
	}
	Lamp(s, {-31.9, 0, SHIP_Z}, .16, 0xF7F0DE);
}

/** What is left of it: rings that lean, and cloth over the back. The cabin stands in front of it. */
void Wreck(Shape &s)
{
	Random r(21);
	struct Rib { double x, wide, high, lean; };
	std::vector<Rib> ribs;
	for (int i = 0; i <= 10; i++) { const double x = 21 - i * 4.6, q = std::max(1.2, Around(x)); const double lean = r.Around(.8), low = r.In(.62, .85); ribs.push_back({x, q * 1.12, q * low * (i < 5 ? 1.05 : .8), lean}); }
	auto on = [&](const Rib &b, double t) { const double a = Pi * t; return V3{b.x + b.lean * std::sin(a), b.wide * std::cos(a), -.35 + b.high * std::pow(std::sin(a), .8)}; };
	const Paint ring = Made(Surface::Metal, 0x8D8A80, .5);
	for (const Rib &b : ribs) {
		std::vector<V3> v, w;
		for (int i = 0; i <= 20; i++) { v.push_back(on(b, i / 20.0)); Rib c = b; c.wide *= .93; c.high *= .93; w.push_back(on(c, i / 20.0) + V3{.0, 0, 0}); }
		s.Tube(v, .085, .085, 8, ring); s.Tube(w, .05, .05, 8, ring);
		for (int i = 1; i < 20; i++) s.Bar(v[i], w[std::min(20, i + 1)], .03, .03, 6, ring);
	}
	for (int k = 1; k < 10; k++) for (size_t i = 0; i + 1 < ribs.size(); i++) if (i > 0 || k % 3 == 0) s.Bar(on(ribs[i], k / 10.0), on(ribs[i + 1], k / 10.0), .05, .05, 7, ring);
	/* The cloth sags between the rings and has a ragged edge. */
	constexpr int NX = 8, NT = 40;
	for (size_t b = 3; b + 1 < ribs.size(); b++) {
		const double from = b == 3 ? .52 : b == 4 ? .3 : b == 5 ? .12 : 0, till = b == 6 ? .78 : 1;
		auto at = [&](int i, int k, double out) {
			const double u = i / static_cast<double>(NX), t = k / static_cast<double>(NT);
			const V3 a = on(ribs[b], t), c = on(ribs[b + 1], t);
			const double sag = std::sin(Pi * u) * .75 * std::sin(Pi * t) + .10 * std::sin(k * 1.7 + b) * std::sin(Pi * u);
			V3 p = Mix(a, c, u); const V3 way = Norm(V3{0, std::cos(Pi * t), std::sin(Pi * t)});
			return p + way * (.10 + out) - V3{0, 0, sag};
		};
		auto n = [&](int i, int k) { return Norm(Cross(at(i, k + 1, 0) - at(i, k - 1, 0), at(std::max(0, i - 1), k, 0) - at(std::min(NX, i + 1), k, 0))); };
		for (int i = 0; i < NX; i++) for (int k = 0; k < NT; k++) {
			const double t = (k + .5) / NT, rag = .04 * std::sin(i * 2.3 + b * 1.1) + .02 * std::sin(i * 5.1);
			if (t < from + rag && from > 0) continue;
			if (t > till + rag && till < 1) continue;
			const int gore = k * 8 / NT;
			const Paint p = (gore == 0 || gore == 7 || (b > 7 && gore % 2 == 0) ? Dyed : Canvas).Times(.78 + .16 * r.Unit());
			const V3 q[4] = {at(i, k, 0), at(i, k + 1, 0), at(i + 1, k + 1, 0), at(i + 1, k, 0)};
			V3 m[4] = {n(i, k), n(i, k + 1), n(i + 1, k + 1), n(i + 1, k)};
			const V3 flat = Norm(Cross(q[1] - q[0], q[2] - q[0]) + Cross(q[2] - q[0], q[3] - q[0]));
			const bool turn = Dot(flat, V3{0, std::cos(Pi * t), std::sin(Pi * t)}) < 0;
			for (V3 &v : m) if (Dot(v, turn ? -flat : flat) < .2) v = turn ? -flat : flat;
			const V3 d = (turn ? flat : -flat) * .03;
			if (!turn) { s.Quad(q, m, p); s.Quad(q[3] + d, q[2] + d, q[1] + d, q[0] + d, p.Times(.7)); }
			else { const V3 q2[4] = {q[3], q[2], q[1], q[0]}, m2[4] = {m[3], m[2], m[1], m[0]}; s.Quad(q2, m2, p); s.Quad(q[0] + d, q[1] + d, q[2] + d, q[3] + d, p.Times(.7)); }
		}
	}
	{ const Placed g(s, s.at.Moved({27.5, -3.2, -.25}).Turned(.5).Rolled(.12)); Gondola(s); }
	/* A sheet on the ground in front, and black earth. */
	for (int i = 0; i < 26; i++) { const double a = r.In(0, 2 * Pi), q = r.In(6, 13); const double x = 2 + q * 1.7 * std::cos(a), y = q * std::sin(a), t = r.In(0, Pi), l = r.In(.8, 2.4); s.Bar({x - l * std::cos(t), y - l * std::sin(t), .06}, {x + l * std::cos(t), y + l * std::sin(t), .06 + r.In(.0, .35)}, .05, .05, 7, i % 3 ? ring : Rust); }
}

/** The four things that it carried, beside each other: they come one at a time. */
void Cheese(Shape &s)
{
	const Paint rind = Made(Surface::Plain, 0xE8A92E, .6), red = Made(Surface::Plain, 0xC5432E, .5), inside = Made(Surface::Plain, 0xF6DE8C, .7);
	Random r(4);
	s.Box({-.9, -1.1, 0}, {.9, 1.1, .14}, Made(Surface::Wood, 0xB98A55, .9), .02);
	for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) for (int n = 0; n < 3 - i; n++) { const double q = r.In(.34, .40); const double x = -.44 + i * .86 + r.Around(.03), y = -.5 + k * .98 + r.Around(.03); s.Lathe({x, y, .14 + n * .30}, {{0, 0}, {q - .05, 0}, {q, .05}, {q, .24}, {q - .05, .29}, {0, .29}}, 30, (i + k + n) % 3 == 0 ? red : rind); }
	/* One rolled away, and one is cut. */
	{ const Placed p(s, s.at.Moved({2.0, .6, .38}).Rolled(Pi / 2)); s.Lathe({0, 0, -.14}, {{0, 0}, {.33, 0}, {.38, .05}, {.38, .24}, {.33, .29}, {0, .29}}, 30, rind); }
	{ const Placed p(s, s.at.Moved({1.3, -1.5, 0})); std::vector<V3> v; for (int i = 0; i <= 10; i++) { const double a = i * .09; v.push_back({0, .5 * std::cos(a), .02 + .5 * std::sin(a)}); } v.push_back({0, 0, .02}); s.Plate(v, 0, .26, inside); }
}
void Piano(Shape &s)
{
	const Paint black = Made(Surface::Wood, 0x35211B, .22), ivory = Made(Surface::Plain, 0xFBF6E8, .35);
	/* A grand piano with its lid up. The keys are at +x. */
	std::vector<V3> edge{{.75, -.75, 0}, {.75, .75, 0}, {-.2, .75, 0}, {-.75, .62, 0}, {-1.05, .30, 0}, {-1.18, -.10, 0}, {-1.18, -.50, 0}, {-1.0, -.75, 0}};
	auto slab = [&](double z0, double z1, const Paint &p, double grow) {
		const V3 mid{-.15, 0, 0};
		const int n = static_cast<int>(edge.size());
		auto at = [&](int i, double z) { const V3 q = mid + (edge[i % n] - mid) * grow; return V3{q.x, q.y, z}; };
		for (int i = 0; i < n; i++) { s.Quad(at(i, z0), at(i + 1, z0), at(i + 1, z1), at(i, z1), p); s.Tri({mid.x, 0, z1}, at(i, z1), at(i + 1, z1), p); s.Tri({mid.x, 0, z0}, at(i + 1, z0), at(i, z0), p); }
	};
	slab(.66, .98, black, 1); slab(.98, .99, Made(Surface::Metal, 0xD9A441, .35), .9);
	s.Box({.70, -.70, .74}, {1.02, .70, .80}, black, .01);
	s.Box({.76, -.62, .80}, {1.0, .62, .825}, ivory, .004);
	for (int i = 0; i < 18; i++) if (i % 7 != 2 && i % 7 != 6) s.Box({.76, -.58 + i * .066, .825}, {.89, -.555 + i * .066, .845}, black, .003);
	for (V3 p : {V3{.6, -.6, 0}, V3{.6, .6, 0}, V3{-.95, -.2, 0}}) { s.Bar(p, p + V3{0, 0, .67}, .045, .07, 14, black); s.Blob(p + V3{0, 0, .04}, {.05, .05, .05}, 10, Brass); }
	{ const Placed p(s, s.at.Moved({0, -.76, 1.0}).Rolled(.85)); s.Box({-1.05, 0, 0}, {.72, 1.45, .03}, black, .01); }
	s.Bar({.2, .45, .98}, {.2, .12, 1.78}, .014, .014, 8, Brass);
	s.Box({1.35, -.38, .44}, {1.68, .38, .52}, Made(Surface::Cloth, 0xA33A34, .8), .02); for (double k : {-1.0, 1.0}) for (double x : {1.39, 1.64}) s.Bar({x, k * .33, 0}, {x, k * .33, .45}, .02, .025, 8, black);
}
void Band(Shape &s)
{
	/* A tuba, a drum and two cases. */
	{ const Placed p(s, s.at.Moved({0, 0, 0}));
		std::vector<V3> loop; for (int i = 0; i <= 26; i++) { const double a = -Pi / 2 + 2 * Pi * i / 26 * 1.12; loop.push_back({.02 * i / 26.0, .30 * std::cos(a), .40 + .34 * std::sin(a)}); }
		s.Tube(loop, .05, .075, 14, Brass);
		s.Lathe({.03, .24, .32}, {{.07, 0}, {.09, .35}, {.13, .62}, {.22, .80}, {.36, .90}, {.40, .92}, {.38, .925}, {.20, .80}, {0, .66}}, 32, Brass);
		for (int i = 0; i < 3; i++) s.Bar({.08, -.06 + i * .08, .30}, {.08, -.06 + i * .08, .62}, .026, .026, 12, Tin);
	}
	{ const Placed p(s, s.at.Moved({.5, 1.25, .5}).Tipped(Pi / 2)); s.Lathe({0, 0, -.22}, {{0, 0}, {.46, 0}, {.50, .02}, {.50, .42}, {.46, .44}, {0, .44}}, 36, Made(Surface::Cloth, 0xF7EFDC, .8)); s.Lathe({0, 0, -.17}, {{.501, 0}, {.515, .01}, {.515, .33}, {.501, .34}}, 36, Made(Surface::Plain, 0xB8392F, .5)); for (double z : {-.24, .16}) s.Lathe({0, 0, z}, {{.50, 0}, {.53, 0}, {.53, .07}, {.50, .07}}, 36, Brass); }
	for (int i = 0; i < 2; i++) { const Placed p(s, s.at.Moved({.3 + i * .5, -1.0 - i * .5, 0}).Turned(.4 + i)); s.Box({-.5, -.16, 0}, {.5, .16, .34}, Made(Surface::Cloth, i ? 0x5A3A2A : 0x31424F, .7), .05); s.Box({-.08, .16, .16}, {.08, .175, .22}, Brass, .004); }
}
void Pig(Shape &s)
{
	const Paint skin = Made(Surface::Plain, 0xF2A9A0, .75), dark = Made(Surface::Plain, 0xD98A84, .8);
	Loft(s, {{-.74, .60, .08, .08, .08}, {-.55, .57, .27, .26, .28}, {-.2, .56, .33, .31, .36}, {.25, .56, .30, .30, .32}, {.55, .54, .22, .22, .22}, {.70, .52, .10, .10, .10}}, 22, [&](V3) { return skin; });
	s.Blob({.82, 0, .60}, {.24, .20, .21}, 18, skin); s.Bar({.98, 0, .56}, {1.10, 0, .55}, .095, .10, 16, dark); for (double k : {1.0, -1.0}) { s.Blob({1.105, k * .035, .56}, {.01, .016, .022}, 8, Made(Surface::Plain, 0x7A4440, .9)); s.Blob({.98, k * .12, .68}, {.022, .02, .026}, 8, Made(Surface::Plain, 0x231A18, .3)); Leaf(s, {.80, k * .13, .74}, Norm({.35, k * .5, .8}), {.8, 0, -.3}, .22, .15, dark); for (double x : {.36, -.46}) { s.Bar({x, k * .17, .34}, {x + .02, k * .18, .06}, .085, .06, 12, skin); s.Bar({x + .02, k * .18, .07}, {x + .02, k * .18, 0}, .062, .066, 12, dark); } }
	std::vector<V3> tail; for (int i = 0; i <= 18; i++) { const double a = i * .6; tail.push_back({-.76 - .012 * i, .05 * std::sin(a), .66 + .05 * std::cos(a)}); } s.Tube(tail, .02, .01, 7, dark);
	/* It has won a prize. */
	{ const Placed p(s, s.at.Moved({.18, .315, .66}).Turned(Pi / 2).Tipped(-.25)); std::vector<V3> c; for (int i = 0; i < 20; i++) { const double a = 2 * Pi * i / 20, q = i % 2 ? .10 : .12; c.push_back({0, q * std::cos(a), q * std::sin(a)}); } s.Plate(c, 0, .02, Made(Surface::Cloth, 0x2F6FB5, .7)); std::vector<V3> d; for (int i = 0; i < 16; i++) d.push_back({0, .06 * std::cos(Pi * i / 8), .06 * std::sin(Pi * i / 8)}); s.Plate(d, .021, .03, Brass); for (double k : {1.0, -1.0}) { const V3 b[] = {{0, k * .01 - .025, -.08}, {0, k * .06 - .03, -.27}, {0, k * .06 + .03, -.27}, {0, k * .01 + .025, -.08}}; s.Plate(b, -.004 - (k > 0 ? .006 : 0), .002, Made(Surface::Cloth, 0x2F6FB5, .7)); } }
}

/** The round thing from the sky: 17 m across, with its lowest place at z = 1.6. */
void Visitor(Shape &s)
{
	const Paint shell = Made(Surface::Metal, 0x8FC7BC, .28), below = Made(Surface::Metal, 0xE9E1CC, .32), dark = Made(Surface::Metal, 0x3E5660, .4);
	s.Lathe({0, 0, 0}, {{0, 1.60}, {1.2, 1.60}, {1.3, 1.66}}, 72, Light);
	s.Lathe({0, 0, 0}, {{1.3, 1.66}, {1.5, 1.62}, {1.7, 1.70}}, 72, Brass);
	s.Lathe({0, 0, 0}, {{1.7, 1.70}, {3.2, 1.95}, {5.2, 2.45}, {7.2, 3.05}, {7.75, 3.25}}, 96, below);
	s.Lathe({0, 0, 0}, {{7.75, 3.25}, {8.25, 3.42}, {8.5, 3.62}, {8.5, 3.70}, {8.25, 3.90}, {7.75, 4.05}}, 96, Brass);
	s.Lathe({0, 0, 0}, {{7.75, 4.05}, {6.6, 4.42}, {5.2, 4.78}, {3.9, 5.12}, {3.25, 5.42}, {3.05, 5.50}}, 96, shell);
	s.Lathe({0, 0, 0}, {{3.05, 5.50}, {3.12, 5.60}, {3.05, 5.72}, {2.85, 5.74}}, 72, Brass);
	/* Seams, rivets and round windows. */
	for (int i = 0; i < 16; i++) {
		const Placed p(s, s.at.Turned(2 * Pi * i / 16));
		s.Beam({7.70, 0, 4.075}, {4.0, 0, 5.105}, {0, 1, 0}, .07, .03, dark, .006); s.Beam({7.6, 0, 3.19}, {1.8, 0, 1.73}, {0, 1, 0}, .07, .03, dark, .006);
		const Placed q(s, s.at.Turned(Pi / 16).Moved({5.75, 0, 4.63}).Tipped(.262));
		if (i % 2 == 0) { s.Lathe({0, 0, 0}, {{.50, -.05}, {.52, .05}, {.42, .10}, {.40, .06}}, 28, Brass); s.Lathe({0, 0, 0}, {{.41, .05}, {.25, .09}, {0, .11}}, 28, Light); }
		else for (int n = 0; n < 5; n++) s.Blob({-.8 + n * .4, 0, .01}, {.05, .05, .03}, 8, Brass);
	}
	/* A dome of glass bars, with somebody in it who waves. */
	for (int i = 0; i < 12; i++) { std::vector<V3> v; for (int k = 0; k <= 10; k++) { const double a = Pi / 2 * k / 10, t = 2 * Pi * i / 12; v.push_back({2.85 * std::cos(a) * std::cos(t), 2.85 * std::cos(a) * std::sin(t), 5.72 + 2.35 * std::sin(a)}); } s.Tube(v, .035, .035, 7, Brass); }
	for (double z : {.35, .72}) { const double q = 2.85 * std::sqrt(1 - z * z); s.Lathe({0, 0, 5.72 + 2.35 * z}, {{q - .03, -.035}, {q + .03, -.035}, {q + .03, .035}, {q - .03, .035}, {q - .03, -.035}}, 48, Brass); }
	s.Blob({0, 0, 8.1}, {.16, .16, .16}, 16, Brass);
	s.Lathe({0, 0, 5.52}, {{2.85, 0}, {0, 0}}, 48, dark); s.Lathe({.7, 0, 5.52}, {{.75, 0}, {.7, .55}, {.85, .62}, {0, .66}}, 32, Varnish); for (int i = 0; i < 6; i++) { const double a = i * 1.05; s.Blob({.7 + .5 * std::cos(a), .5 * std::sin(a), 6.21}, {.07, .07, .05}, 10, Made(Surface::Lamp, i % 2 ? 0xE8583A : 0x5AD08E, .4)); }
	const Paint moss = Made(Surface::Plain, 0x8CC66A, .7), coat = Made(Surface::Cloth, 0xD9772F, .8);
	s.Lathe({-.55, 0, 5.52}, {{.34, 0}, {.30, .45}, {.16, .82}, {.10, .90}}, 24, coat); s.Blob({-.55, 0, 6.78}, {.34, .42, .40}, 24, moss);
	for (double k : {1.0, -1.0}) { s.Blob({-.26, k * .17, 6.84}, {.08, .11, .13}, 14, Made(Surface::Plain, 0x1E1B22, .15)); s.Bar({-.55, k * .12, 7.12}, {-.50, k * .24, 7.46}, .018, .018, 8, moss); s.Blob({-.50, k * .24, 7.48}, {.06, .06, .06}, 10, Made(Surface::Lamp, 0xF7D065, .4)); }
	{ const V3 v[] = {{-.50, .24, 6.22}, {-.40, .55, 6.35}, {-.38, .66, 6.75}}; s.Tube(v, .07, .06, 10, coat); s.Blob({-.38, .67, 6.84}, {.05, .09, .10}, 12, moss); const V3 w[] = {{-.50, -.24, 6.22}, {-.25, -.42, 6.0}, {.0, -.35, 6.15}}; s.Tube(w, .07, .06, 10, coat); }
}
/** Lamps that run around its edge. */
void VisitorRing(Shape &s)
{
	for (int i = 0; i < 24; i++) { const double a = 2 * Pi * i / 24; s.Blob({8.46 * std::cos(a), 8.46 * std::sin(a), 3.66}, {.17, .17, .17}, 14, Made(Surface::Lamp, i % 3 == 0 ? 0xF7B23C : i % 3 == 1 ? 0xF0644A : 0x7FE0C4, .35)); }
}
/** Three legs and a stair, from z = 2.3 down to -1.1: the rails lie a metre below its place. */
void VisitorLegs(Shape &s)
{
	for (int i = 0; i < 3; i++) { const Placed p(s, s.at.Turned(2 * Pi * i / 3 + Pi / 2)); s.Bar({4.6, 0, 2.6}, {6.1, 0, -.75}, .16, .12, 16, Tin); s.Bar({3.2, 0, 2.05}, {5.55, 0, .5}, .08, .08, 12, Brass); s.Lathe({6.15, 0, -1.1}, {{.85, 0}, {.85, .10}, {.6, .24}, {.2, .36}, {0, .4}}, 28, Brass); }
	const Placed p(s, s.at.Turned(-Pi / 6));
	for (double k : {1.0, -1.0}) s.Beam({3.3, k * .5, 1.95}, {5.9, k * .5, -1.05}, {0, 1, 0}, .08, .16, Tin, .01);
	for (int i = 0; i < 9; i++) { const double t = (i + .5) / 9; s.Box({3.3 + 2.6 * t - .14, -.46, 1.95 - 3 * t - .02}, {3.3 + 2.6 * t + .14, .46, 1.95 - 3 * t + .02}, Brass, .005); }
}
/** A tent, a telescope, and a very long stick that points at -x. */
void Study(Shape &s)
{
	const Paint cloth = Made(Surface::Cloth, 0xF3E9D0, .85), stripe = Made(Surface::Cloth, 0xCF5A3C, .85);
	{ const Placed p(s, s.at.Moved({3.4, 1.8, 0}).Turned(.2));
		for (int i = 0; i < 8; i++) for (double k : {1.0, -1.0}) { const double x0 = -1.7 + i * .425, x1 = x0 + .425; const Paint &c = i % 2 ? stripe : cloth; const V3 a{x0, k * 1.6, .55}, b{x1, k * 1.6, .55}, d{x1, 0, 2.5}, e{x0, 0, 2.5}; const V3 in{0, 0, -.03}; if (k > 0) { s.Quad(b, a, e, d, c); s.Quad(d + in, e + in, a + in, b + in, c.Times(.7)); } else { s.Quad(a, b, d, e, c); s.Quad(e + in, d + in, b + in, a + in, c.Times(.7)); } }
		for (double x : {-1.66, 1.66}) { s.Bar({x, 0, 0}, {x, 0, 2.62}, .035, .03, 8, Varnish); for (double k : {1.0, -1.0}) { s.Bar({x, k * 1.56, 0}, {x, k * 1.56, .56}, .025, .025, 7, Varnish); s.Bar({x, k * 1.56, .55}, {x, k * 2.3, 0}, .01, .01, 5, Rope); } }
		s.Box({-.7, -.5, .70}, {.7, .5, .76}, Varnish, .01); for (double x : {-.6, .6}) for (double y : {-.4, .4}) s.Bar({x, y, 0}, {x, y, .70}, .025, .025, 7, Varnish);
		s.Box({-.4, -.3, .76}, {.1, .1, .775}, White, .002); s.Lathe({.4, .15, .76}, {{0, 0}, {.10, 0}, {.03, .14}, {.03, .24}, {.05, .26}}, 16, Glass); s.Box({.15, -.38, .76}, {.5, -.1, .9}, Made(Surface::Cloth, 0x7A3B2E, .8), .01); }
	/* The telescope. */
	const V3 head{.6, -1.7, 1.35}; for (int i = 0; i < 3; i++) { const double a = i * 2.094; s.Bar(head, {head.x + .55 * std::cos(a), head.y + .55 * std::sin(a), 0}, .03, .022, 8, Varnish); }
	s.Bar(head + V3{.45, 0, -.02}, head + V3{-.55, 0, .30}, .05, .085, 16, Brass); s.Bar(head + V3{-.55, 0, .30}, head + V3{-.75, 0, .365}, .10, .10, 16, Iron);
	/* The stick on its rests. */
	for (double x : {.9, -1.6}) { s.Bar({x, -.2, 0}, {x, .1, 1.35}, .03, .03, 8, Varnish); s.Bar({x, .4, 0}, {x, .1, 1.35}, .03, .03, 8, Varnish); }
	s.Bar({2.0, .1, 1.28}, {-6.0, .1, 1.62}, .045, .025, 10, Varnish); s.Blob({-6.1, .1, 1.625}, {.13, .13, .13}, 14, stripe); for (int i = 0; i < 6; i++) s.Bar({1.0 - i * 1.1, .1, 1.3225 + i * .0467}, {.75 - i * 1.1, .1, 1.333 + i * .0467}, .05, .05, 10, White);
}

/** An old aeroplane without marks. Its propeller is a piece of its own, at (5.75, 0, 0). The middle of its body is at z = 0. */
void Raider(Shape &s)
{
	const Paint grey = Made(Surface::Metal, 0x6F6A7A, .5), pale = Made(Surface::Metal, 0xAEB0B4, .5), edge = Made(Surface::Metal, 0x4A4655, .5);
	Fuselage f; f.length = 11.4; f.wide = .66; f.tall = .80; f.z = 0; f.nose = 2.6; f.tail = 7.2; f.droop = 0; f.lift = .35; f.blunt = .42; f.end = .12; f.cut = 4.5; f.closed = true;
	f.Skin(s, {-.35}, [&](int part, double) { return part == 0 ? pale : grey; });
	Nacelle(s, {5.6, 0, 0}, .76, 1.7, edge, true);
	BothWings(s, {{{2.4, .05, -.42}, 2.5, .34}, {{2.3, 2.3, -.72}, 2.4, .32}, {{1.7, 6.4, -.10}, 1.6, .20}, {{1.3, 7.1, .0}, .9, .10}}, grey, pale, edge, edge);
	BothWings(s, {{{-4.0, .05, .35}, 1.4, .13}, {{-4.3, 2.1, .38}, 1.0, .10}, {{-4.5, 2.5, .39}, .6, .05}}, grey, pale, edge, edge);
	{ const Slice v[] = {{{-3.9, 0, .30}, 1.7, .14}, {{-4.7, 0, 1.55}, 1.1, .11}, {{-5.0, 0, 1.85}, .6, .05}}; Wing(s, v, {0, 1, 0}, grey, grey, edge, edge); }
	for (double k : {1.0, -1.0}) { s.Beam({1.7, k * 2.2, -.85}, {1.9, k * 2.25, -1.65}, {0, 1, 0}, .22, .5, grey, .08); s.Blob({1.75, k * 2.25, -1.62}, {.72, .20, .34}, 20, edge); { const Placed w(s, AlongY(s.at.Moved({1.8, k * 2.25, -1.78}))); s.Lathe({0, 0, -.08}, {{0, 0}, {.26, 0}, {.34, .04}, {.34, .12}, {.26, .16}, {0, .16}}, 22, air::Rubber); } }
	/* Two seats below a long hood. */
	for (int i = 0; i < 5; i++) { const double x = 1.55 - i * .62; std::vector<V3> v; for (int k = 0; k <= 10; k++) { const double a = Pi * k / 10; v.push_back({x, .43 * std::cos(a), .60 + .52 * std::sin(a)}); } s.Tube(v, .025, .025, 7, edge); }
	s.Blob({.32, 0, .60}, {1.35, .40, .49}, 26, Glass);
	/* Two parcels below its wings, with ribbons, because nobody was hurt. */
	for (double k : {1.0, -1.0}) { s.Blob({1.2, k * 3.5, -.98}, {.60, .17, .17}, 18, edge); s.Box({1.0, k * 3.5 - .03, -.86}, {1.4, k * 3.5 + .03, -.60}, pale, .01); for (int i = 0; i < 4; i++) { const double a = Pi / 4 + i * Pi / 2; s.Beam({.72, k * 3.5 + .10 * std::cos(a), -.98 + .10 * std::sin(a)}, {.50, k * 3.5 + .20 * std::cos(a), -.98 + .20 * std::sin(a)}, {0, -std::sin(a), std::cos(a)}, .02, .16, pale, .004); } }
}

/** Broken turf that stands up: 3 m wide, with its low side at x = 0 and its earth to +x. */
void Clod(Shape &s)
{
	Random r(8);
	const Paint earth = Made(Surface::Plain, 0x7A5638, .95), deep = Made(Surface::Plain, 0x553A26, .95), turf = Made(Surface::Leaf, 0x7FA54A, .9);
	for (int i = 0; i < 5; i++) {
		const double y = -1.25 + i * .62, wide = r.In(.30, .40), high = r.In(.35, .85), lean = r.In(.25, .6);
		const Placed p(s, s.at.Moved({r.Around(.12), y, 0}).Turned(r.Around(.2)).Tipped(-lean));
		const V3 a[] = {{0, -wide, -.5}, {0, wide, -.5}, {0, wide * .9, high * .8}, {0, wide * .1, high}, {0, -wide * .8, high * .85}};
		s.Plate(a, -.10, .30, i % 2 ? earth : deep); s.Plate(a, -.19, -.101, turf);
		for (int k = 0; k < 9; k++) { const double t = r.In(-.8, .8); Leaf(s, {-.18, wide * t, high * r.In(.2, .85)}, Norm({-1, r.Around(.6), r.In(.2, 1)}), {0, 1, 0}, r.In(.10, .22), .03, Vary(turf, r, .2)); }
		for (int k = 0; k < 3; k++) { const V3 at{.30, wide * r.Around(.7), high * r.In(.2, .7)}; const V3 root[] = {at, at + V3{.14, r.Around(.1), -.08}, at + V3{.2, r.Around(.15), -.28}}; s.Tube(root, .014, .006, 5, Made(Surface::Wood, 0xA98558, .9)); }
	}
	for (int i = 0; i < 14; i++) { const double q = r.In(.06, .22); s.Blob({r.In(-.6, 1.6), r.Around(1.5), q * .3}, {q, q * r.In(.7, 1.2), q * .7}, 7, i % 3 ? earth : Made(Surface::Stone, 0xA79C8C, .9)); }
}
/** Trestle with red and white boards and a lamp, 2.4 m wide along y. */
void Warning(Shape &s)
{
	const Paint red = Made(Surface::Plain, 0xD8432F, .5), white = Made(Surface::Plain, 0xF8F2E4, .5);
	for (double k : {1.0, -1.0}) for (double x : {-.32, .32}) s.Beam({x, k * .95, 0}, {0, k * .95, 1.12}, {0, 1, 0}, .08, .05, Varnish, .008);
	for (double z : {.95, .55}) for (int i = 0; i < 6; i++) s.Box({.03 + (1.12 - z) * .28, -1.2 + i * .4, z - .10}, {.07 + (1.12 - z) * .28, -.8 + i * .4, z + .10}, i % 2 ? red : white, .004);
	s.Bar({0, .95, 1.1}, {0, .95, 1.2}, .05, .05, 10, Iron); s.Lathe({0, .95, 1.2}, {{.09, 0}, {.10, .12}, {.06, .2}, {0, .22}}, 16, Made(Surface::Lamp, 0xF7A02E, .4));
}

/** The line of the water is at z = 0. Its bow is at x = 27. */
void Submarine(Shape &s)
{
	const Paint hull = Made(Surface::Metal, 0x3F7F78, .42), low = Made(Surface::Metal, 0xA8513A, .6), deck = Made(Surface::Wood, 0xB98A58, .8), dark = Made(Surface::Metal, 0x2B4A4C, .5);
	Loft(s, {{-28, -.55, .12, .15, .15}, {-26, -.6, .5, .8, .6}, {-20, -.75, 1.5, 1.6, 1.5}, {-10, -1.0, 2.55, 2.2, 2.3}, {2, -1.1, 2.9, 2.35, 2.5}, {13, -1.0, 2.55, 2.2, 2.3}, {21, -.6, 1.75, 1.75, 2.0}, {25.6, -.1, .75, 1.0, 1.5}, {27, .1, .12, .5, .7}}, 36, [&](V3 p) { return p.z < -.45 ? low : hull; });
	/* A deck of boards. */
	auto half = [](double x) { const double u = (x - 1) / 20; return 1.05 * std::sqrt(std::max(.02, 1 - u * u)); };
	auto top = [](double x) { return 1.46 - .0011 * (x - 2) * (x - 2); };
	for (int i = 0; i < 38; i++) {
		const double x0 = -18 + i, x1 = x0 + .97;
		const Paint p = i % 2 ? deck : deck.Times(.9);
		auto c = [&](double x, double k, double down) { return V3{x, k * half(x), top(x) - down}; };
		s.Quad(c(x0, -1, 0), c(x1, -1, 0), c(x1, 1, 0), c(x0, 1, 0), p);
		s.Quad(c(x0, -1, .6), c(x1, -1, .6), c(x1, -1, 0), c(x0, -1, 0), dark); s.Quad(c(x1, 1, .6), c(x0, 1, .6), c(x0, 1, 0), c(x1, 1, 0), dark);
		if (i == 0) s.Quad(c(x0, 1, .6), c(x0, -1, .6), c(x0, -1, 0), c(x0, 1, 0), dark);
		if (i == 37) s.Quad(c(x1, -1, .6), c(x1, 1, .6), c(x1, 1, 0), c(x1, -1, 0), dark);
	}
	for (double k : {1.0, -1.0}) {
		std::vector<V3> v; for (int i = 0; i <= 17; i++) { const double x = -17 + i * 2.2; v.push_back({x, k * (half(x) - .04), top(x) + .85}); s.Bar({x, k * (half(x) - .04), top(x) - .1}, {x, k * (half(x) - .04), top(x) + .87}, .018, .018, 7, Iron); } s.Tube(v, .016, .016, 6, Iron);
		for (int i = 0; i < 9; i++) { const double x = -11 + i * 3.1; const Placed p(s, s.at.Moved({x, k * (2.36 - .0022 * (x - 2) * (x - 2)), .20}).Turned(k * Pi / 2).Tipped(-.44)); const Placed q(s, FaceForward(s.at)); s.Lathe({0, 0, -.12}, {{.30, 0}, {.31, .14}, {.22, .18}, {.21, .14}}, 24, Brass); s.Lathe({0, 0, -.12}, {{.215, .13}, {0, .16}}, 24, Light); }
		{ const Slice v2[] = {{{19.6, k * 1.5, .2}, 2.0, .22}, {{19.0, k * 3.6, .2}, 1.3, .14}}; Wing(s, v2, {0, 0, 1}, dark, dark, Brass, Brass); }
	}
	/* Its tower, with a bridge for the captain. */
	Hull t; t.step = .3; t.levels = {{1.0, 5.4, -1.8, 1.05, 1.0}, {3.6, 5.1, -1.5, 1.0, .95}, {4.4, 5.0, -1.45, .95, .9}}; t.Skin(s, [&](double) { return hull; }); t.Band(s, 4.3, 4.42, .05, Brass); t.Band(s, 1.42, 1.55, .05, Brass);
	for (double k : {1.0, -1.0}) for (int i = 0; i < 3; i++) t.Window(s, k, .1 + i * 1.3, .7 + i * 1.3, 3.0, 3.6, .29, Brass);
	std::vector<V3> rim; for (int i = 0; i <= 40; i++) { const double u = 5.0 * (i <= 20 ? i / 20.0 : (40 - i) / 20.0); const V3 q = t.P(u, 4.4, i <= 20 ? 1 : -1); rim.push_back({q.x, q.y, 5.35}); if (i % 5 == 0 && i < 40) s.Bar({q.x * .97, q.y * .97, 4.3}, {q.x, q.y, 5.35}, .025, .025, 8, Iron); } rim.back() = Mix(rim[39], rim[40], .93); s.Tube(rim, .03, .03, 8, Brass);
	s.Bar({.2, 0, 4.3}, {.2, 0, 7.0}, .16, .13, 14, dark); s.Bar({-.7, .35, 4.3}, {-.7, .35, 8.4}, .035, .015, 8, Iron); s.Bar({-.7, -.35, 4.3}, {-.7, -.35, 6.2}, .11, .11, 12, dark); s.Lathe({-.7, -.35, 6.1}, {{.11, 0}, {.22, .1}, {.24, .25}, {.12, .32}, {0, .33}}, 18, dark);
	s.Lathe({3.9, 0, 4.4}, {{.09, 0}, {.07, .8}, {.20, .85}, {.22, .98}, {0, 1.0}}, 18, Brass);
	/* Hatches, a small boat, and the rudder. */
	for (double x : {11.0, -8.5}) { s.Lathe({x, 0, top(x)}, {{.48, 0}, {.48, .14}, {.40, .2}, {0, .26}}, 26, Brass); s.Bar({x - .2, 0, top(x) + .3}, {x + .2, 0, top(x) + .3}, .03, .03, 8, Iron); }
	s.Bar({24.5, 0, .9}, {24.5, 0, 2.6}, .03, .02, 8, Iron); s.Bar({24.5, 0, 2.6}, {5.0, 0, 5.3}, .012, .012, 5, Iron); s.Bar({-1.2, 0, 5.3}, {-24.5, 0, .4}, .012, .012, 5, Iron);
	{ const Slice v[] = {{{-24.2, 0, -2.4}, 2.8, .2}, {{-24.4, 0, 1.4}, 2.0, .16}}; Wing(s, v, {0, 1, 0}, dark, dark, Brass, Brass); }
}
/** Its middle is at the origin and it looks along x. */
void Periscope(Shape &s) { s.Bar({0, 0, -2.2}, {0, 0, .1}, .075, .075, 14, Brass); s.Bar({-.12, 0, .1}, {.26, 0, .1}, .13, .13, 16, Brass); s.Bar({.26, 0, .1}, {.285, 0, .1}, .105, .105, 16, Glass); }

} // namespace

void MakeTrouble(Shape &s, int i)
{
	switch (i) {
		case piece::AIRSHIP: Airship(s); break;
		case piece::AIRSHIP_WRECK: Wreck(s); break;
		case piece::LOAD_BAND: Band(s); break;
		case piece::LOAD_CHEESE: Cheese(s); break;
		case piece::LOAD_PIG: Pig(s); break;
		case piece::LOAD_PIANO: Piano(s); break;
		case piece::VISITOR: Visitor(s); break;
		case piece::VISITOR_RING: VisitorRing(s); break;
		case piece::VISITOR_LEGS: VisitorLegs(s); break;
		case piece::VISITOR_STUDY: Study(s); break;
		case piece::RAIDER: Raider(s); break;
		case piece::CLOD: Clod(s); break;
		case piece::WARNING_FENCE: Warning(s); break;
		case piece::SUBMARINE: Submarine(s); break;
		case piece::PERISCOPE: Periscope(s); break;
		default: break;
	}
}

} // namespace rv::art
