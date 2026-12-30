// Riverfold: models of signs, land posts, the toll house, the monument of a roundabout, station towers and halls over yards.
#include "kit.h"
#include "rvart/place.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Tint = Made(Surface::Metal, 0xFFFFFF, .45, true), Flat = Made(Surface::Plain, 0xFFFFFF, .55, true), Grey = Made(Surface::Metal, 0xAEB4B6, .45), Pale = Made(Surface::Plain, 0xFBF6E8, .5), Red = Made(Surface::Plain, 0xD8432F, .5), Blue = Made(Surface::Plain, 0x2F74B5, .5), Yellow = Made(Surface::Plain, 0xF7BE2D, .5), Ink = Made(Surface::Plain, 0x2C2F36, .6);
const Paint Wash = Made(Surface::Plaster, 0xF6EAD0, .9);

using Line = std::vector<V3>; // Places in y and z.

/** Paint on a sign that looks along x, at the height `x`: a convex shape, anticlockwise for who looks at it. */
void Mark2(Shape &s, const Line &p, double x, const Paint &c) { for (size_t i = 1; i + 1 < p.size(); i++) s.Tri({x, p[0].y, p[0].z}, {x, p[i].y, p[i].z}, {x, p[i + 1].y, p[i + 1].z}, c); }
Line Round(double y, double z, double r, int n = 40, double turn = 0) { Line o; for (int i = 0; i < n; i++) { const double a = turn + 2 * Pi * i / n; o.push_back({0, y + r * std::cos(a), z + r * std::sin(a)}); } return o; }
/** A shape with round corners around these places. */
Line Soft(const Line &c, double r)
{
	Line o;
	const int n = static_cast<int>(c.size());
	for (int i = 0; i < n; i++) {
		const V3 in = Norm(c[i] - c[(i + n - 1) % n]), out = Norm(c[(i + 1) % n] - c[i]);
		const double a = std::atan2(-in.y, in.z), turn = std::acos(std::clamp(Dot(in, out), -1.0, 1.0));
		for (int k = 0; k <= 5; k++) { const double t = a + turn * k / 5; o.push_back({0, c[i].y + r * std::cos(t), c[i].z + r * std::sin(t)}); }
	}
	return o;
}
/** The post of a road sign, with a plate behind the sign. */
void Pole(Shape &s, double high)
{
	s.Lathe({0, 0, -.35}, {{.035, 0}, {.035, high + .35}, {.045, high + .355}, {.045, high + .39}, {0, high + .41}}, 14, Grey);
	s.Lathe({0, 0, -.02}, {{.10, 0}, {.10, .03}, {.055, .07}, {.036, .08}}, 14, Grey);
}

/** A sign of metal: grey at the back. */
void Disc(Shape &s, const Line &edge, const Paint &rim) { s.Plate(edge, .045, .058, Grey); s.Plate(edge, .0585, .07, rim); }
void Arrow(Shape &s, V3 from, V3 to, double w, double x, const Paint &c)
{
	const V3 d = Norm(to - from), n{0, -d.z, d.y}; // Left of its way.
	const V3 neck = to - d * (w * 3.2);
	Mark2(s, {from - n * w, neck - n * w, neck + n * w, from + n * w}, x, c);
	Mark2(s, {neck - n * (w * 2.5), to, neck + n * (w * 2.5)}, x, c);
}

void GiveWay(Shape &s)
{
	Pole(s, 2.95);
	const double z = 2.62;
	auto tri = [&](double q) { return Line{{0, -.40 * q, z + .23 * q}, {0, 0, z - .46 * q}, {0, .40 * q, z + .23 * q}}; };
	Disc(s, Soft(tri(1), .06), Red); Mark2(s, Soft(tri(.62), .035), .074, Pale);
}
void First(Shape &s)
{
	Pole(s, 2.95);
	const double z = 2.6;
	auto dia = [&](double q) { return Line{{0, q, z}, {0, 0, z + q}, {0, -q, z}, {0, 0, z - q}}; };
	Disc(s, Soft(dia(.40), .05), Pale); Mark2(s, Soft(dia(.25), .03), .074, Yellow);
}
void RingSign(Shape &s, double k)
{
	Pole(s, 2.95);
	const double z = 2.62;
	Disc(s, Round(0, z, .40), Pale); Mark2(s, Round(0, z, .37), .074, Blue);
	for (int i = 0; i < 3; i++) {
		const double a = i * 2 * Pi / 3 + .3;
		constexpr int N = 9;
		auto at = [&](double r, double t) { return V3{0, r * std::cos(t), z + r * std::sin(t)}; };
		for (int j = 0; j < N; j++) { const double t = a + k * 1.25 * j / N, u = a + k * 1.25 * (j + 1) / N; if (k > 0) Mark2(s, {at(.185, t), at(.255, t), at(.255, u), at(.185, u)}, .078, Pale); else Mark2(s, {at(.185, u), at(.255, u), at(.255, t), at(.185, t)}, .078, Pale); }
		const double e = a + k * 1.25, tip = e + k * .52;
		if (k > 0) Mark2(s, {at(.13, e), at(.31, e), at(.205, tip)}, .078, Pale); else Mark2(s, {at(.13, e), at(.205, tip), at(.31, e)}, .078, Pale);
	}
}
void OneWaySign(Shape &s)
{
	Pole(s, 2.95);
	const double z = 2.6;
	auto box = [&](double q) { return Line{{0, q, z - q}, {0, q, z + q}, {0, -q, z + q}, {0, -q, z - q}}; };
	Disc(s, Soft(box(.32), .05), Pale); Mark2(s, Soft(box(.31), .035), .074, Blue);
	Arrow(s, {0, 0, z - .24}, {0, 0, z + .27}, .055, .078, Pale);
}
void NoEntry(Shape &s)
{
	Pole(s, 2.95);
	const double z = 2.62;
	Disc(s, Round(0, z, .40), Pale); Mark2(s, Round(0, z, .37), .074, Red);
	Mark2(s, {{0, .26, z - .065}, {0, .26, z + .065}, {0, -.26, z + .065}, {0, -.26, z - .065}}, .078, Pale);
}
void TollSign(Shape &s)
{
	Pole(s, 2.95);
	const double z = 2.62;
	Disc(s, Round(0, z, .40), Red); Mark2(s, Round(0, z, .31), .074, Pale);
	/* Two coins, and the line where one stops. */
	const Paint gold = Made(Surface::Metal, 0xE2A436, .35);
	s.Plate(Round(-.07, z + .08, .115, 28), .076, .086, gold); s.Plate(Round(.085, z + .05, .115, 28), .0765, .094, gold.Times(1.15)); Mark2(s, Round(.085, z + .05, .075, 24), .096, gold.Times(.8));
	Mark2(s, {{0, .21, z - .165}, {0, .21, z - .115}, {0, -.21, z - .115}, {0, -.21, z - .165}}, .078, Ink);
}
/** A low board with three arrows, for the middle of a roundabout. They point to the right for who comes. */
void Bend(Shape &s, double k)
{
	for (double y : {-.75, .75}) { s.Box({-.05, y - .05, -.4}, {.03, y + .05, .98}, Pine, .01); s.Box({-.06, y - .06, .98}, {.04, y + .06, 1.01}, Pine.Times(.8), .008); }
	s.Box({.03, -1.0, .38}, {.075, 1.0, .90}, Pale, .02);
	Mark2(s, {{0, .96, .42}, {0, .96, .86}, {0, -.96, .86}, {0, -.96, .42}}, .079, Red);
	for (int i = 0; i < 3; i++) {
		const double y = (i - 1) * .60, b = .44, m = .64, t = .84, w = .20;
		auto at = [&](double u, double z) { return V3{0, y + k * u, z}; };
		const Line low{at(-.20, b), at(-.20 + w, b), at(.0 + w, m), at(.0, m)}, high{at(.0, m), at(.0 + w, m), at(-.20 + w, t), at(-.20, t)};
		auto put = [&](Line l) { if (k < 0) std::reverse(l.begin(), l.end()); Mark2(s, l, .083, Pale); };
		put(low); put(high);
	}
}
/** Two posts and a board of wood, 2.4 x .8 m, with an empty face on both sides. */
void WordSign(Shape &s)
{
	Random r(1907);
	for (double y : {-1.02, 1.02}) {
		s.Lathe({0, y, -.5}, {{.085, 0}, {.075, .7}, {.07, 2.55}, {.085, 2.58}, {.085, 2.63}, {.05, 2.70}, {.075, 2.78}, {.06, 2.86}, {0, 2.89}}, 14, Vary(Pine, r, .08));
		for (int i = 0; i < 5; i++) { const double a = i * 1.26 + y, q = .16 + .05 * (i % 2); Bloom(s, {q * std::cos(a), y + q * std::sin(a), .20 + .05 * (i % 3)}, {0, 0, 1}, .06, Vary(Made(Surface::Plain, i % 2 ? 0xF6D36A : 0xE2553F, .8), r, .1)); s.Bar({q * std::cos(a), y + q * std::sin(a), -.05}, {q * std::cos(a), y + q * std::sin(a), .20 + .05 * (i % 3)}, .007, .006, 5, Green); }
	}
	s.Box({-.045, -1.24, 1.16}, {.045, 1.24, 2.04}, Flat, .02);
	for (double k : {-1.0, 1.0}) s.Box({k > 0 ? .040 : -.062, -1.17, 1.23}, {k > 0 ? .062 : -.040, 1.17, 1.97}, Pale, .008);
	/* A small roof against the rain. */
	for (double k : {-1.0, 1.0}) s.Beam({k * .005, 0, 2.17}, {k * .21, 0, 2.05}, {0, 1, 0}, 2.62, .035, Pine.Times(k > 0 ? .85 : .78), .01);
	s.Bar({0, -1.33, 2.19}, {0, 1.33, 2.19}, .028, .028, 8, Pine.Times(.7));
}
void Closed(Shape &s)
{
	/* Stands on the sleepers, between the rails. */
	for (double y : {-.48, .48}) { s.Beam({0, y, -.1}, {0, y, 1.72}, {0, 1, 0}, .10, .10, Pine, .012); s.Beam({-.72, y, -.08}, {-.02, y, 1.05}, {0, 1, 0}, .08, .08, Pine.Times(.9), .012); }
	s.Box({.05, -1.35, 1.02}, {.10, 1.35, 1.52}, Pale, .015);
	Mark2(s, {{0, 1.31, 1.06}, {0, 1.31, 1.48}, {0, -1.31, 1.48}, {0, -1.31, 1.06}}, .104, Red);
	Mark2(s, {{0, 1.12, 1.20}, {0, 1.12, 1.34}, {0, -1.12, 1.34}, {0, -1.12, 1.20}}, .108, Pale);
	for (double y : {-1.12, 1.12}) { s.Bar({.07, y, 1.52}, {.07, y, 1.60}, .03, .03, 10, Iron); s.Lathe({.07, y, 1.60}, {{.085, 0}, {.095, .04}, {.095, .13}, {.05, .21}, {0, .22}}, 18, Made(Surface::Lamp, 0xF0442E, .35)); }
	s.Beam({-.03, -.95, .55}, {-.03, .95, .55}, {1, 0, 0}, .05, .11, Pine.Times(.85), .01);
}
void LandPost(Shape &s)
{
	/* A post of oak, with a band in the colour of the company and its sun. It looks along x. */
	Random r(1911);
	s.Box({-.09, -.09, -.5}, {.09, .09, .98}, Vary(Oak, r, .1), .02);
	s.Box({-.115, -.115, .98}, {.115, .115, 1.03}, Limestone, .012);
	{ const double z = 1.03, q = .10, h = .16; const V3 t{0, 0, z + h}, a{q, -q, z}, b{q, q, z}, c{-q, q, z}, d{-q, -q, z}; s.Tri(a, b, t, Limestone); s.Tri(b, c, t, Limestone); s.Tri(c, d, t, Limestone); s.Tri(d, a, t, Limestone); }
	s.Box({-.10, -.10, .62}, {.10, .10, .86}, Flat, .012);
	Line sun; for (int i = 0; i <= 12; i++) { const double a = Pi * i / 12; sun.push_back({0, .042 * std::cos(a), .715 + .042 * std::sin(a)}); }
	s.Plate(sun, .10, .108, Brass); s.Box({.099, -.065, .690}, {.107, .065, .706}, Brass, .002);
	s.Lathe({0, 0, -.06}, {{.26, 0}, {.24, .08}, {.14, .12}, {0, .121}}, 14, Rubble);
	for (int i = 0; i < 16; i++) { const double a = r.In(0, 6.28), q = r.In(.16, .28), turn = r.In(0, 6.28); Leaf(s, {q * std::cos(a), q * std::sin(a), -.02}, Norm({std::cos(a) * .4, std::sin(a) * .4, 1}), {std::cos(turn), std::sin(turn), 0}, r.In(.14, .26), .035, Vary(Green, r, .2)); }
}

/** A window in a wall that looks along x. `at` is the middle of its lower edge. */
void Pane(Shape &s, V3 at, double wide, double high, int bars, int rows, const Paint &frame)
{
	const Placed p(s, s.at.Moved(at));
	s.Box({-.04, -wide / 2 - .08, -.08}, {.05, wide / 2 + .08, high + .08}, frame, .015); s.Box({.04, -wide / 2, 0}, {.065, wide / 2, high}, Glass, .005);
	for (int i = 1; i <= bars; i++) { const double y = -wide / 2 + wide * i / (bars + 1); s.Box({.05, y - .02, .004}, {.085, y + .02, high - .004}, frame, .005); }
	for (int i = 1; i < rows; i++) { const double z = high * i / rows; s.Box({.05, -wide / 2 + .004, z - .02}, {.08, wide / 2 - .004, z + .02}, frame, .005); }
}

/** 2.6 m along the road and 2.0 m deep. It looks at the road, along x. */
void TollHouse(Shape &s)
{
	Random r(1913);
	constexpr double X = .92, Y = 1.25, H = 2.35;
	s.Box({-X - .10, -Y - .10, -.4}, {X + .10, Y + .10, .16}, Limestone, .025);
	s.Box({-X, -Y, .16}, {X, Y, H}, Wash, .02);
	/* Boards below, in the colour of the company. */
	for (int side = 0; side < 4; side++) { const bool long_ = side % 2 == 0; const double q = long_ ? X : Y, w = long_ ? Y : X; const Placed p(s, s.at.Turned(side * Pi / 2)); const int n = static_cast<int>(2 * w / .2); for (int i = 0; i < n; i++) s.Box({q - .01, -w + 2 * w * i / n + .006, .17}, {q + .035, -w + 2 * w * (i + 1) / n - .006, .92}, Flat, .008); s.Box({q - .01, -w - .02, .92}, {q + .06, w + .02, .98}, White, .012); }
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) s.Box({x * X - .06, y * Y - .06, .17}, {x * X + .06, y * Y + .06, H}, White, .012);
	Pane(s, {X, 0, 1.12}, 1.35, .90, 2, 1, White);
	s.Box({X - .02, -.78, 1.00}, {X + .34, .78, 1.05}, Pine, .012); // A shelf for the money.
	{ const Placed p(s, s.at.Turned(Pi / 2)); Pane(s, {Y, 0, 1.12}, .9, .90, 1, 1, White); }
	{ const Placed p(s, s.at.Turned(-Pi / 2)); s.Box({Y - .02, -.42, .17}, {Y + .05, .42, 2.12}, White, .015); s.Box({Y + .04, -.35, .18}, {Y + .07, .35, 2.05}, Flat, .01); s.Box({Y + .06, -.24, 1.25}, {Y + .085, .24, 1.85}, Glass, .006); s.Blob({Y + .10, .27, 1.08}, {.03, .03, .03}, 10, Brass); }
	/* The roof. */
	constexpr double E = .42, TOP = 3.25;
	for (double k : {1.0, -1.0}) { const V3 a{k * (X + E), -k * (Y + .30), H - .06}, b{k * (X + E), k * (Y + .30), H - .06}, c{0, k * (Y + .30), TOP}, d{0, -k * (Y + .30), TOP}; TilePlane(s, a, b, c, d, Cover::Pantile, r); }
	RidgeTiles(s, {0, -Y - .32, TOP + .10}, {0, Y + .32, TOP + .10}, Cover::Pantile, r);
	for (double k : {1.0, -1.0}) { const V3 g[] = {{0, X, H - .02}, {0, 0, TOP - .10}, {0, -X, H - .02}}; const Placed p(s, s.at.Turned(k * Pi / 2)); s.Plate(g, Y - .06, Y, Wash); s.Box({Y - .01, -.10, H + .22}, {Y + .02, .10, H + .42}, Flat, .01); }
	/* A lamp and a bell for who comes at night. */
	s.Bar({X, .95, 2.30}, {X + .32, .95, 2.30}, .018, .018, 8, Iron); Lantern(s, {X + .30, .95, 2.28}, .75);
	s.Lathe({X + .16, -.95, 2.02}, {{.085, 0}, {.075, .03}, {.05, .10}, {.02, .14}, {0, .145}}, 14, Brass); s.Bar({X, -.95, 2.18}, {X + .16, -.95, 2.165}, .012, .012, 6, Iron);
	{ const Placed pot(s, s.at.Moved({0, 0, -.16}));
	s.Lathe({X + .30, 1.05, .0}, {{.13, .16}, {.17, .42}, {.18, .44}, {.18, .47}, {.14, .47}, {0, .46}}, 16, Clay);
	for (int i = 0; i < 9; i++) { const double a = i * .7, q = .04 + .012 * i; Bloom(s, {X + .30 + q * std::cos(a), 1.05 + q * std::sin(a), .62 + .02 * (i % 3)}, {0, 0, 1}, .055, Vary(Made(Surface::Plain, i % 2 ? 0xF3EFE4 : 0xE2553F, .8), r, .1)); s.Bar({X + .30 + q * .4 * std::cos(a), 1.05 + q * .4 * std::sin(a), .45}, {X + .30 + q * std::cos(a), 1.05 + q * std::sin(a), .62}, .006, .006, 5, Green); } }
}

/** The wheel of an old locomotive on a base of stone: 3.6 m high. It stands across x. */
void Wheel(Shape &s)
{
	Random r(1917);
	s.Lathe({0, 0, -.5}, {{1.75, 0}, {1.75, .72}, {1.68, .76}, {1.45, .77}, {1.45, 1.02}, {1.38, 1.07}, {0, 1.075}}, 40, Limestone);
	for (double k : {-1.0, 1.0}) s.Box({-.28, k * .62 - .24, .56}, {.28, k * .62 + .24, .98}, Limestone, .03);
	const Placed placed(s, s.at.Moved({0, 0, 2.32}));
	constexpr int N = 64, SPOKES = 14;
	constexpr double R = 1.62;
	auto on = [](double x, double q, double a) { return V3{x, q * std::cos(a), q * std::sin(a)}; };
	/* Tyre with its flange, as a ring with this section. */
	const std::vector<std::pair<double, double>> cut{{-.15, R - .20}, {.15, R - .20}, {.15, R - .02}, {-.09, R}, {-.10, R + .055}, {-.15, R + .055}};
	const Paint steel = Made(Surface::Metal, 0xB8BDBF, .32);
	for (int i = 0; i < N; i++) for (size_t k = 0; k < cut.size(); k++) { const double a = 2 * Pi * i / N, b = 2 * Pi * (i + 1) / N; const auto [x0, q0] = cut[k]; const auto [x1, q1] = cut[(k + 1) % cut.size()]; s.Quad(on(x0, q0, a), on(x1, q1, a), on(x1, q1, b), on(x0, q0, b), k >= 2 ? steel : Tint); }
	for (int i = 0; i < SPOKES; i++) { const double a = 2 * Pi * (i + .5) / SPOKES; const Placed p(s, s.at.Rolled(a)); s.Beam({0, .30, 0}, {0, R - .17, 0}, {1, 0, 0}, .11, .085, Tint, .02); }
	/* The weight, opposite the crank. */
	for (double k : {-1.0, 1.0}) { const double a0 = Pi * .5 - .62, a1 = Pi * .5 + .62; Line o; for (int i = 0; i <= 12; i++) o.push_back(on(0, R - .19, a0 + (a1 - a0) * i / 12)); s.Plate(o, k > 0 ? .06 : -.10, k > 0 ? .10 : -.06, Tint); }
	{ const Placed p(s, s.at.Tipped(Pi / 2)); s.Lathe({0, 0, -.22}, {{.36, 0}, {.38, .03}, {.38, .41}, {.36, .44}, {.20, .44}, {.18, .50}, {.12, .53}, {0, .535}}, 30, Tint); s.Lathe({0, 0, -.24}, {{0, 0}, {.17, .001}, {.17, .03}}, 24, Brass); s.Lathe({.62, 0, .0}, {{.17, .02}, {.17, .20}, {.11, .21}, {.11, .34}, {.08, .36}, {0, .361}}, 22, Brass); }
	const Placed low(s, s.at.Moved({0, 0, -2.32}));
	for (int i = 0; i < 26; i++) { const double a = 2 * Pi * i / 26, q = 1.95 + .08 * (i % 2); Bloom(s, {q * std::cos(a), q * std::sin(a), .28 + .05 * (i % 3)}, {0, 0, 1}, .10, Vary(Made(Surface::Plain, i % 3 == 0 ? 0xF6D36A : i % 3 == 1 ? 0xE2553F : 0xF3EFE4, .8), r, .1)); for (int k = 0; k < 4; k++) { const double w = r.In(0, 6.28); Leaf(s, {q * std::cos(a), q * std::sin(a), -.02}, Norm({std::cos(w) * .5, std::sin(w) * .5, 1}), {std::cos(w), std::sin(w), 0}, r.In(.2, .34), .07, Vary(Green, r, .2)); } }
}

constexpr double T = 2.1; ///< Half the width of a tower.

/** Walls of a tower around an opening in one side: that side is given by its opening, `wide` and `high` above z0. */
void Opening(Shape &s, double z0, double z1, double wide, double high, const Paint &wall)
{
	s.Box({T - .28, -T + .28, z0}, {T, -wide / 2, z1}, wall, .01); s.Box({T - .28, wide / 2, z0}, {T, T - .28, z1}, wall, .01);
	s.Box({T - .28, -wide / 2, z0 + high}, {T, wide / 2, z1}, wall, .01);
}
void Quoins(Shape &s, double z0, double z1)
{
	const int n = static_cast<int>((z1 - z0) / .38);
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) for (int i = 0; i < n; i++) { const double a = i % 2 ? .46 : .30, b = i % 2 ? .30 : .46, z = z0 + (z1 - z0) * i / n; s.Box({x > 0 ? T - a : -T - .035, y > 0 ? T - b : -T - .035, z + .006}, {x > 0 ? T + .035 : -T + a, y > 0 ? T + .035 : -T + b, z + (z1 - z0) / n - .006}, Limestone, .015); }
}
/** The lower part, 5.6 m high: it is stretched to the height of the bridge. The door looks along x. */
void Shaft(Shape &s)
{
	constexpr double H = 5.6;
	s.Box({-T - .12, -T - .12, -1.6}, {T + .12, T + .12, .10}, Limestone, .03);
	s.Box({T + .10, -1.15, -1.2}, {T + .75, 1.15, .06}, Limestone.Times(.94), .03);
	Opening(s, .10, H, 1.80, 2.65, Wash);
	for (int side = 1; side < 4; side++) {
		const Placed p(s, s.at.Turned(side * Pi / 2));
		s.Box({T - .28, side == 2 ? -T + .28 : -T + .28, .10}, {T, T - .28, H}, Wash, .01);
		if (side != 2) { Pane(s, {T, 0, 1.5}, .85, 2.3, 1, 4, White); s.Box({T - .02, -.62, 1.28}, {T + .12, .62, 1.40}, Limestone, .015); }
	}
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) s.Box({x > 0 ? T - .28 : -T, y > 0 ? T - .28 : -T, .10}, {x > 0 ? T : -T + .28, y > 0 ? T : -T + .28, H}, Wash, .008);
	Quoins(s, .12, H - .16);
	/* The arch of the door, with an open pair of doors, and the first steps behind it. */
	constexpr int N = 11;
	for (int i = 0; i < N; i++) { const double a = Pi * i / N + .012, b = Pi * (i + 1) / N - .012, r0 = .85, r1 = i == N / 2 ? 1.30 : 1.16; const V3 o[] = {{0, r0 * std::cos(a), 1.90 + r0 * std::sin(a)}, {0, r1 * std::cos(a), 1.90 + r1 * std::sin(a)}, {0, r1 * std::cos(b), 1.90 + r1 * std::sin(b)}, {0, r0 * std::cos(b), 1.90 + r0 * std::sin(b)}}; s.Plate(o, T - .24, T + (i == N / 2 ? .10 : .07), i % 2 ? Limestone : Limestone.Times(.95)); }
	for (double k : {-1.0, 1.0}) {
		s.Box({T - .24, k > 0 ? .85 : -1.16, .10}, {T + .07, k > 0 ? 1.16 : -.85, 1.88}, Limestone, .02);
		/* The corner between the arch and the wall above. */
		for (int i = 0; i < 9; i++) { const double y0 = .90 * i / 9, y1 = .90 * (i + 1) / 9, z = 1.90 + .85 * std::sqrt(std::max(0.0, 1 - (y0 / .85) * (y0 / .85))); s.Box({T - .22, k > 0 ? y0 : -y1, z}, {T - .02, k > 0 ? y1 : -y0, 2.82}, Wash, .003); }
		s.Beam({T + .02, k * .98, 1.0}, {T + .72, k * 1.24, 1.0}, {0, 0, 1}, 1.74, .06, Flat, .01);
		for (double z : {.55, 1.2}) s.Beam({T + .10, k * (.98 + .03 - .06), z}, {T + .64, k * (1.24 - .06 - .03), z}, {0, 0, 1}, .45, .03, White, .008);
	}
	for (int i = 0; i < 9; i++) s.Box({T - .75 - (i + 1) * .30, -1.1, .10}, {T - .75 - i * .30, 1.1, .10 + (i + 1) * .19}, Limestone.Times(.90 - .02 * (i % 2)), .01);
	s.Quad({-T + .3, -T + .28, .11}, {T - .3, -T + .28, .11}, {T - .3, T - .28, .11}, {-T + .3, T - .28, .11}, Clay.Times(.8));
	s.Bar({T + .02, 0, 3.05}, {T + .42, 0, 3.05}, .02, .02, 8, Iron); Lantern(s, {T + .40, 0, 3.03}, .85);
	/* A small round window above, and a band. */
	s.Plate(Round(0, 4.15, .52, 32), T - .02, T + .05, Limestone); s.Plate(Round(0, 4.15, .40, 32), T + .04, T + .07, Glass);
	{ const Placed p(s, s.at.Moved({T + .07, 0, 4.15})); s.Box({0, -.025, -.38}, {.025, .025, .38}, White, .005); s.Box({0, -.38, -.025}, {.022, .38, .025}, White, .005); }
	s.Box({-T - .10, -T - .10, H - .16}, {T + .10, T + .10, H - .02}, Limestone, .025);
}
/** The room at the height of the bridge, which comes in from -x, and the roof. */
void TowerTop(Shape &s)
{
	Random r(1931);
	constexpr double H = 3.15, E = .55, PEAK = 6.3;
	s.Box({-T, -T, -.10}, {T, T, -.005}, Oak, .01);
	{ const Placed p(s, s.at.Turned(Pi)); Opening(s, -.01, H, 1.95, 2.45, Wash); for (double k : {-1.0, 1.0}) s.Box({T - .02, k > 0 ? .975 : -1.12, .0}, {T + .05, k > 0 ? 1.12 : -.975, 2.45}, Flat, .015); s.Box({T - .02, -1.12, 2.45}, {T + .05, 1.12, 2.62}, Flat, .015); }
	for (int side : {0, 1, 3}) {
		const Placed p(s, s.at.Turned(side * Pi / 2));
		s.Box({T - .28, -T + .28, -.01}, {T, T - .28, H}, Wash, .01);
		for (double y : side == 0 ? std::vector<double>{} : std::vector<double>{-.62, .62}) { Pane(s, {T, y, .95}, .80, 1.55, 1, 3, White); s.Box({T - .02, y - .52, .75}, {T + .10, y + .52, .85}, Limestone, .012); }
	}
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) s.Box({x > 0 ? T - .28 : -T, y > 0 ? T - .28 : -T, -.01}, {x > 0 ? T : -T + .28, y > 0 ? T : -T + .28, H}, Wash, .008);
	Quoins(s, .0, H - .1);
	/* A clock on the front, above the name. It shows ten past ten; its hands do not turn. */
	{ const Placed p(s, s.at.Moved({T, 0, 1.92})); s.Plate(Round(0, 0, .74, 40), -.02, .09, Flat); s.Plate(Round(0, 0, .64, 40), .08, .105, Pale); for (int i = 0; i < 12; i++) { const Placed q(s, s.at.Rolled(i * Pi / 6)); s.Box({.10, .50, -.018}, {.112, i % 3 ? .57 : .60, .018}, Ink, .003); } { const Placed q(s, s.at.Rolled(Pi / 2 + .95)); s.Box({.108, -.06, -.028}, {.122, .33, .028}, Ink, .004); } { const Placed q(s, s.at.Rolled(Pi / 2 - 1.05)); s.Box({.118, -.08, -.02}, {.130, .48, .02}, Ink, .004); } s.Bar({.10, 0, 0}, {.14, 0, 0}, .045, .04, 12, Brass); }
	/* Brackets below the eaves. */
	for (int side = 0; side < 4; side++) { const Placed p(s, s.at.Turned(side * Pi / 2)); for (int i = 0; i < 6; i++) { const double y = -1.75 + i * .70; const V3 b[] = {{T, y, H - .52}, {T + .22, y, H - .20}, {T + .42, y, H - .10}}; s.Tube(b, .035, .035, 6, Flat); } }
	s.Box({-T - .12, -T - .12, H - .10}, {T + .12, T + .12, H + .02}, Flat, .02);
	/* Four planes, a little steeper than a tent. */
	for (int side = 0; side < 4; side++) { const Placed p(s, s.at.Turned(side * Pi / 2)); const double w = T + E; TilePlane(s, {w, -w, H}, {w, w, H}, {.10, .10, PEAK}, {.10, -.10, PEAK}, Cover::Pantile, r); RidgeTiles(s, {w + .02, w + .02, H + .12}, {.12, .12, PEAK + .08}, Cover::Pantile, r); }
	s.Lathe({0, 0, PEAK - .15}, {{.34, 0}, {.30, .22}, {.12, .34}, {.08, .55}, {.17, .70}, {.17, .80}, {.06, .95}, {.02, 1.35}, {0, 1.36}}, 20, Brass);
}

/* ---- The hall over the bays. ---- */

void Column(Shape &s)
{
	/* 5.4 m high, up to the beam. */
	s.Box({-.24, -.24, -.4}, {.24, .24, .32}, Limestone, .03);
	s.Lathe({0, 0, .30}, {{.19, 0}, {.19, .10}, {.14, .16}, {.13, 1.05}, {.17, 1.10}, {.17, 1.18}, {.105, 1.25}, {.092, 4.30}, {.14, 4.36}, {.14, 4.44}, {.10, 4.50}, {.17, 4.90}, {.19, 4.96}, {.19, 5.095}}, 22, Tint);
	for (int i = 0; i < 4; i++) {
		const Placed p(s, s.at.Turned(i * Pi / 2));
		const double q = i % 2 ? 1.25 : 1.45;
		std::vector<V3> bow; for (int k = 0; k <= 9; k++) { const double a = Pi / 2 * k / 9; bow.push_back({.10 + q * (1 - std::cos(a)), 0, 4.15 + 1.20 * std::sin(a)}); }
		s.Tube(bow, .042, .042, 8, Tint);
		/* A ring in the corner. */
		std::vector<V3> ring; for (int k = 0; k <= 16; k++) { const double a = 2 * Pi * k / 16; ring.push_back({.40 + .17 * std::cos(a), 0, 5.05 + .17 * std::sin(a)}); }
		s.Tube(ring, .022, .022, 6, Tint);
	}
}
void HallBeam(Shape &s)
{
	/* 3.8 m along x: its lower side is z = 0. Two girders with lattice between them, and the gutter of the roofs on top. */
	constexpr double L = 1.9;
	s.Box({-L, -.11, .0}, {L, .11, .055}, Tint, .008); s.Box({-L, -.11, .28}, {L, .11, .335}, Tint, .008);
	for (int i = 0; i < 8; i++) { const double a = -L + i * 2 * L / 8, b = a + 2 * L / 8; s.Beam({a + .02, .012, .05}, {b - .02, .012, .285}, {0, 1, 0}, .02, .035, Tint, .004); s.Beam({a + .02, -.012, .285}, {b - .02, -.012, .05}, {0, 1, 0}, .02, .035, Tint, .004); }
	s.Box({-L, -.20, .335}, {L, .20, .37}, Zinc, .006); for (double k : {-1.0, 1.0}) s.Box({-L, k * .20 - .015, .335}, {L, k * .20 + .015, .52}, Zinc, .006);
	/* A lamp. */
	s.Bar({0, 0, .02}, {0, 0, -.30}, .012, .012, 6, Iron); s.Lathe({0, 0, -.52}, {{.27, 0}, {.26, .03}, {.10, .16}, {.05, .24}, {0, .245}}, 20, Tint); s.Lathe({0, 0, -.56}, {{0, 0}, {.07, .015}, {.09, .06}, {.06, .10}}, 14, Light);
}
constexpr int RIBS = 12;
V3 OnVault(int i, double more) { const double a = Pi * i / RIBS; return {0, (2.36 + more) * std::cos(a), (1.42 + more) * std::sin(a) + .16}; }

void Vault(Shape &s)
{
	/* 3.8 m along x and 5 m wide: metal below, glass above, and bows of iron. */
	constexpr double L = 1.9;
	for (int i = 0; i < RIBS; i++) {
		const V3 a = OnVault(i, 0), b = OnVault(i + 1, 0), c = OnVault(i, .05), d = OnVault(i + 1, .05), e{L, 0, 0};
		const Paint &p = i < 3 || i >= RIBS - 3 ? Tint : Glass;
		s.Quad(c - e, c + e, d + e, d - e, p); s.Quad(b - e, b + e, a + e, a - e, p);
	}
	for (int i = 0; i <= RIBS; i++) { const V3 m = OnVault(i, .055); s.Beam(m - V3{L, 0, 0}, m + V3{L, 0, 0}, Norm({0, -m.z, m.y}), .05, .045, i == RIBS / 2 ? Tint : White, .006); }
	for (double x : {-1.425, -.475, .475, 1.425}) { std::vector<V3> o; for (int i = 0; i <= RIBS; i++) o.push_back(OnVault(i, .06) + V3{x, 0, 0}); s.Tube(o, .032, .032, 6, White); }
	for (double x : {-.95, .95}) { std::vector<V3> o; for (int i = 0; i <= RIBS; i++) o.push_back(OnVault(i, -.05) + V3{x, 0, 0}); s.Tube(o, .038, .038, 6, Tint); s.Bar({x, -2.3, .20}, {x, 2.3, .20}, .016, .016, 6, Tint); s.Bar({x, 0, .20}, {x, 0, 1.53}, .012, .012, 6, Tint); }
	/* An opening along the top for the air. */
	s.Box({-L, -.34, 1.66}, {L, .34, 1.72}, Tint, .012); for (double x : {-1.6, -.8, 0.0, .8, 1.6}) for (double k : {-1.0, 1.0}) s.Box({x - .03, k * .30 - .02, 1.56}, {x + .03, k * .30 + .02, 1.665}, Tint, .005);
}
void HallEnd(Shape &s)
{
	/* A fan of glass that closes the end of a vault. It looks along x. */
	const V3 hub{0, 0, .16};
	for (int i = 0; i < RIBS; i++) { const V3 a = OnVault(i, -.02), b = OnVault(i + 1, -.02); Line in{hub + Norm(a - hub) * .5, a, b, hub + Norm(b - hub) * .5}; Mark2(s, in, .0, Glass); std::reverse(in.begin(), in.end()); for (size_t k = 1; k + 1 < in.size(); k++) s.Tri({-.03, in[0].y, in[0].z}, {-.03, in[k].y, in[k].z}, {-.03, in[k + 1].y, in[k + 1].z}, Glass); }
	Line sun; for (int i = 0; i <= RIBS; i++) sun.push_back(hub + Norm(OnVault(i, -.02) - hub) * .5);
	s.Plate(sun, -.05, .05, Tint); s.Plate(Round(0, .36, .09, 16), .045, .08, Brass);
	for (int i = 1; i < RIBS; i++) { const V3 a = OnVault(i, .02), d = Norm(a - hub); s.Beam(hub + d * .48 + V3{-.015, 0, 0}, a + V3{-.015, 0, 0}, {1, 0, 0}, .07, .04, White, .006); }
	std::vector<V3> bow, mid; for (int i = 0; i <= RIBS; i++) { bow.push_back(OnVault(i, .03) + V3{.0, 0, 0}); const V3 a = OnVault(i, 0); mid.push_back(hub + (a - hub) * .62 + V3{.0, 0, 0}); }
	s.Tube(bow, .075, .075, 10, Tint); s.Tube(mid, .024, .024, 6, White);
	s.Box({-.09, -2.42, .02}, {.09, 2.42, .17}, Tint, .015);
	/* A hem of small boards below. */
	for (int i = 0; i < 20; i++) { const double y = -2.38 + i * .238, long_ = i % 2 ? .34 : .24; s.Box({-.02, y + .006, .03 - long_}, {.02, y + .232, .025}, i % 2 ? Tint : White, .008); }
	s.Lathe({0, 0, OnVault(RIBS / 2, .1).z}, {{.08, 0}, {.05, .10}, {.09, .20}, {.05, .30}, {.02, .55}, {0, .56}}, 12, Brass);
}
void Glow(Shape &s, uint32_t colour) { s.Blob({0, 0, 0}, {1, 1, 1}, 16, Made(Surface::Lamp, colour, .3)); }

/* ---- A lookout. ---- */

const Paint Plank = Made(Surface::Wood, 0xFFFFFF, .8, true);

void ViewDeck(Shape &s)
{
	Random r(1951);
	constexpr int N = 11; const double w = 2.5 / N;
	for (int i = 0; i < N; i++) { const double y = -1.25 + i * w; s.Box({-1.6 - r.Unit() * .03, y + .008, -.05}, {1.6 + r.Unit() * .03, y + w - .008, 0}, Vary(Plank, r, .10), .008); }
	for (double x : {-1.45, 0.0, 1.45}) s.Box({x - .05, -1.25, -.21}, {x + .05, 1.25, -.05}, Plank.Times(.72), .01);
}
/** 2.5 m along y, with a cross in each half. x is outside. */
void ViewRail(Shape &s)
{
	Random r(1952);
	for (double y : {-1.20, 0.0, 1.20}) { s.Box({-.05, y - .05, -.22}, {.05, y + .05, 1.06}, Vary(Plank.Times(.9), r, .06), .012); s.Blob({0, y, 1.09}, {.055, .055, .045}, 10, Plank); }
	s.Box({-.075, -1.25, .96}, {.075, 1.25, 1.01}, Vary(Plank, r, .05), .015);
	s.Box({-.03, -1.25, .10}, {.03, 1.25, .18}, Vary(Plank, r, .05), .01);
	for (double y : {-.60, .60}) for (double k : {-1.0, 1.0}) s.Beam({k * .012, y - .54, k > 0 ? .19 : .95}, {k * .012, y + .54, k > 0 ? .95 : .19}, {1, 0, 0}, .035, .07, Vary(Plank, r, .08), .006);
}
/** For a coin. It looks along x. */
void ViewScope(Shape &s)
{
	s.Lathe({0, 0, 0}, {{.20, 0}, {.20, .03}, {.12, .07}, {.055, .12}, {.045, .30}, {.045, .98}, {.075, 1.00}, {.075, 1.04}, {.04, 1.06}, {.04, 1.13}, {0, 1.13}}, 20, Tint);
	s.Box({-.09, -.07, .72}, {.09, .07, .96}, Tint.Times(.85), .02); s.Box({-.095, -.02, .86}, {-.088, .02, .90}, Brass, .003); s.Box({-.096, -.035, .75}, {-.088, .035, .80}, Iron, .003);
	for (double k : {-1.0, 1.0}) s.Beam({0, k * .115, 1.10}, {0, k * .115, 1.34}, {1, 0, 0}, .05, .025, Tint, .008);
	s.Bar({0, -.115, 1.12}, {0, .115, 1.12}, .022, .022, 10, Tint);
	const Placed placed(s, s.at.Moved({0, 0, 1.32}).Tipped(Pi / 2 + .05));
	s.Lathe({0, 0, -.34}, {{0, 0}, {.05, 0}, {.05, .03}, {.035, .04}, {.035, .10}, {.055, .13}, {.075, .20}, {.075, .52}, {.095, .56}, {.095, .74}, {.085, .75}, {.080, .70}, {0, .70}}, 22, Tint);
	for (double z : {-.13, .17}) s.Lathe({0, 0, z}, {{.076, 0}, {.084, .005}, {.084, .035}, {.076, .04}}, 22, Brass);
	s.Lathe({0, 0, .355}, {{.078, 0}, {0, .012}}, 20, Glass);
}
/** The view as a picture, `w` x `h` around the origin: who looks at it stands at -x. */
void Landscape(Shape &s, double w, double h, uint64_t seed)
{
	Random r(seed);
	const auto at = [&](double u, double v, double d) { return V3{-d, w * (.5 - u), h * (v - .5)}; }; // u to the right, v up.
	const auto lie = [&](double u0, double v0, double u1, double v1, double d, uint32_t c) { s.Quad(at(u0, v0, d), at(u1, v0, d), at(u1, v1, d), at(u0, v1, d), Made(Surface::Plain, c, .6)); };
	const auto hill = [&](double u, double wide, double foot, double v, double d, uint32_t c) { constexpr int N = 9; const Paint p = Made(Surface::Plain, c, .6); for (int i = 0; i < N; i++) { const auto e = [&](int k) { const double t = 2.0 * k / N - 1; return at(std::clamp(u + t * wide, 0.0, 1.0), foot + (v - foot) * (1 - t * t), d); }; const double a = std::clamp(u + (2.0 * i / N - 1) * wide, 0.0, 1.0), b = std::clamp(u + (2.0 * (i + 1) / N - 1) * wide, 0.0, 1.0); if (b - a > .001) s.Quad(at(a, foot, d), at(b, foot, d), e(i + 1), e(i), p); } };
	lie(0, .45, 1, 1, .001, 0xBFE0EA); lie(0, 0, 1, .46, .001, 0x5FA3BC);
	{ constexpr int N = 14; for (int i = 0; i < N; i++) { const double p = 2 * Pi * i / N, q = 2 * Pi * (i + 1) / N, k = h / w; s.Tri(at(.74, .80, .002), at(.74 + .10 * k * std::cos(p), .80 + .10 * std::sin(p), .002), at(.74 + .10 * k * std::cos(q), .80 + .10 * std::sin(q), .002), Made(Surface::Plain, 0xF7C95A, .6)); } }
	hill(.28, .36, .45, .86, .0025, 0x8FA7B5); hill(.62, .40, .45, .72, .003, 0x7E9C93); hill(.05, .40, .42, .62, .0035, 0x6F9A5C); hill(.95, .34, .42, .58, .004, 0x5F8E50);
	hill(.18, .42, 0, .24, .0045, 0x86B04F); hill(.85, .45, 0, .16, .005, 0x9BBE5A);
	for (int i = 0; i < 5; i++) { const double u = .06 + i * .055, v = .13 + r.Unit() * .05; s.Tri(at(u - .022, v, .006), at(u + .022, v, .006), at(u, v + .19, .006), Made(Surface::Plain, i % 2 ? 0x3F6F33 : 0x4F7F3C, .6)); }
	s.Tri(at(.52, .30, .0055), at(.585, .30, .0055), at(.55, .47, .0055), Made(Surface::Plain, 0xFFF9EC, .6)); lie(.515, .265, .595, .30, .0055, 0xB5533A);
}
void ViewBoard(Shape &s)
{
	for (double y : {-.55, .55}) { s.Box({-.05, y - .05, -.02}, {.05, y + .05, .86}, Plank, .012); s.Box({-.09, y - .09, 0}, {.09, y + .09, .03}, Iron, .008); }
	const Placed placed(s, s.at.Moved({.0, 0, .98}).Tipped(.95));
	s.Box({0, -.80, -.33}, {.05, .80, .33}, Plank.Times(.85), .015);
	Landscape(s, 1.48, .54, 5); // The frame lies around it.
	for (double k : {-1.0, 1.0}) { s.Box({-.022, -.80, k * .30 - .03}, {.0, .80, k * .30 + .03}, Plank, .008); s.Box({-.022, k * .77 - .03, -.27}, {.0, k * .77 + .03, .27}, Plank, .008); }
}
/** A painter stands at -x. */
void Easel(Shape &s)
{
	Random r(1956);
	for (double k : {-1.0, 1.0}) s.Beam({-.10, k * .34, 0}, {.10, k * .05, 1.72}, {0, 1, 0}, .035, .025, Pine, .006);
	s.Beam({.62, 0, 0}, {.10, 0, 1.55}, {0, 1, 0}, .035, .025, Pine.Times(.9), .006);
	s.Box({-.10, -.36, .80}, {.03, .36, .835}, Pine, .008);
	{ const Placed placed(s, s.at.Moved({-.035, 0, 1.13}).Tipped(.115)); s.Box({.0, -.36, -.29}, {.022, .36, .29}, White, .006); Landscape(s, .68, .54, 9); }
	/* Paint, brushes in a glass, and a stool. */
	constexpr uint32_t DABS[] = {0xD9483B, 0xF7C948, 0x2F6FA8, 0x3E8E6A, 0xFFF9EC};
	for (int i = 0; i < 5; i++) s.Blob({-.065, -.28 + i * .07, .838}, {.018, .024, .010}, 8, Made(Surface::Plain, DABS[i], .4));
	s.Lathe({-.05, .22, .835}, {{0, 0}, {.03, 0}, {.034, .09}, {.028, .09}, {.026, .02}, {0, .02}}, 12, Glass);
	for (int i = 0; i < 4; i++) s.Bar({-.05, .22, .85}, {-.05 + .04 * std::cos(i * 1.7), .22 + .04 * std::sin(i * 1.7), 1.04}, .005, .004, 5, Vary(Pine, r, .2));
	s.Lathe({-.75, .42, .42}, {{0, 0}, {.17, 0}, {.18, .025}, {.17, .05}, {0, .05}}, 18, Plank);
	for (int i = 0; i < 3; i++) { const double a = i * 2 * Pi / 3; s.Bar({-.75 + .20 * std::cos(a), .42 + .20 * std::sin(a), 0}, {-.75 + .09 * std::cos(a), .42 + .09 * std::sin(a), .43}, .016, .016, 7, Pine); }
}
/** A cloth with squares, 1.7 m wide, and what is on it. */
void Picnic(Shape &s)
{
	Random r(1957);
	constexpr int N = 8; const double w = 1.7 / N; const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .9, true), light = Made(Surface::Cloth, 0xFFF9EC, .9);
	const auto z = [](int i, int k) { return .012 + .008 * std::sin(i * 1.9 + k) * std::cos(k * 1.4); };
	for (int i = 0; i < N; i++) for (int k = 0; k < N; k++) { const double x = -.85 + i * w, y = -.85 + k * w; s.Quad({x, y, z(i, k)}, {x + w, y, z(i + 1, k)}, {x + w, y + w, z(i + 1, k + 1)}, {x, y + w, z(i, k + 1)}, (i + k) % 2 ? cloth : light); }
	/* A basket with two lids and a handle. */
	const Paint reed = Made(Surface::Wood, 0xB9824A, .85);
	for (int i = 0; i < 5; i++) s.Box({-.02 - i * .006, .28 - i * .006, .02 + i * .045}, {.32 + i * .006, .74 + i * .006, .062 + i * .045}, Vary(reed, r, .12), .015);
	for (double k : {-1.0, 1.0}) s.Beam({.15, .51 + k * .01, .255}, {.15, .51 + k * .25, k > 0 ? .255 : .33}, {1, 0, 0}, .36, .02, reed.Times(1.1), .008);
	{ std::vector<V3> bow; for (int i = 0; i <= 10; i++) { const double t = Pi * i / 10; bow.push_back({.15 + .18 * std::cos(t), .51, .22 + .24 * std::sin(t)}); } s.Tube(bow, .012, .012, 7, reed.Times(.8)); }
	s.Lathe({-.38, .35, .02}, {{0, 0}, {.042, 0}, {.044, .17}, {.016, .23}, {.016, .30}, {0, .30}}, 14, Made(Surface::Glass, 0x3E6B3A, .15));
	const Paint plate = Made(Surface::Plain, 0xFBF6E8, .3);
	for (const V3 &p : {V3{-.35, -.10, .02}, V3{.25, -.25, .02}, V3{-.15, -.52, .02}}) s.Lathe(p, {{0, 0}, {.08, 0}, {.13, .018}, {.125, .022}, {.07, .010}, {0, .010}}, 20, plate);
	s.Lathe({.25, -.25, .03}, {{0, 0}, {.08, 0}, {.08, .06}, {0, .06}}, 18, Made(Surface::Plain, 0xF2C75A, .6)); // Cheese.
	s.Beam({-.45, -.12, .06}, {-.25, -.08, .06}, {0, 1, 0}, .085, .06, Made(Surface::Plain, 0xC98A4A, .8), .025); // Bread.
	for (int i = 0; i < 4; i++) s.Blob({-.15 + .045 * std::cos(i * 1.6), -.52 + .045 * std::sin(i * 1.6), .062 + (i == 3) * .04}, {.034, .034, .032}, 10, Made(Surface::Plain, i % 2 ? 0xD9483B : 0x9BBE3A, .4));
}

} // namespace

void MakePlace(Shape &s, int i)
{
	switch (i) {
		case piece::SIGN_GIVE: GiveWay(s); break;
		case piece::SIGN_FIRST: First(s); break;
		case piece::SIGN_RING: RingSign(s, 1); break;
		case piece::SIGN_RING_LEFT: RingSign(s, -1); break;
		case piece::SIGN_ONE_WAY: OneWaySign(s); break;
		case piece::SIGN_NO_ENTRY: NoEntry(s); break;
		case piece::SIGN_TOLL: TollSign(s); break;
		case piece::SIGN_BEND: Bend(s, 1); break;
		case piece::SIGN_BEND_LEFT: Bend(s, -1); break;
		case piece::WORD_SIGN: WordSign(s); break;
		case piece::TRACK_CLOSED: Closed(s); break;
		case piece::LAND_POST: LandPost(s); break;
		case piece::TOLL_HOUSE: TollHouse(s); break;
		case piece::RING_WHEEL: Wheel(s); break;
		case piece::DOOR_SHAFT: Shaft(s); break;
		case piece::DOOR_TOP: TowerTop(s); break;
		case piece::HALL_COLUMN: Column(s); break;
		case piece::HALL_BEAM: HallBeam(s); break;
		case piece::HALL_VAULT: Vault(s); break;
		case piece::HALL_END: HallEnd(s); break;
		case piece::VIEW_DECK: ViewDeck(s); break;
		case piece::VIEW_RAIL: ViewRail(s); break;
		case piece::VIEW_SCOPE: ViewScope(s); break;
		case piece::VIEW_BOARD: ViewBoard(s); break;
		case piece::EASEL: Easel(s); break;
		case piece::PICNIC: Picnic(s); break;
		case piece::GLOW_WHITE: Glow(s, 0xFFF6DC); break;
		case piece::GLOW_RED: Glow(s, 0xFF3A28); break;
		case piece::GLOW_GREEN: Glow(s, 0x3DE070); break;
		default: break;
	}
}

} // namespace rv::art
