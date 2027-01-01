// Riverfold: vehicles of the toy world. Each one is something from a toy box or a kitchen, with real windows, doors and lamps.
#include "plane_kit.h"
#include "rail_kit.h"
#include "ship_kit.h"
#include "ship_plan.h"
#include "sleek.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Enamel = Made(Surface::Metal, 0xFFFFFF, .22, true), Bright = Made(Surface::Metal, 0xFBF3E2, .3), Milk = Second(Bright), Gold = Made(Surface::Metal, 0xE9B44A, .28), Pane = Made(Surface::Glass, 0x2C4452, .08), Ink = Made(Surface::Plain, 0x2A2730, .6);
const Paint Hide = Made(Surface::Plain, 0xFFFFFF, .55, true), Rubber = Made(Surface::Plain, 0x3A3034, .9), Wooden = Made(Surface::Wood, 0xE2B57C, .55), Sheet1 = Made(Surface::Plain, 0xFBF8F0, .8), Tinted = Made(Surface::Plain, 0xFFFFFF, .7, true);

/** Round body along x that remembers its slices, so that windows and paint can lie on it. */
struct Round {
	std::vector<LoftCut> cut;
	LoftCut At(double x) const
	{
		/* The same smooth curve as in Loft. x falls or grows from slice to slice. */
		const int n = static_cast<int>(this->cut.size());
		auto slice = [&](double t) {
			const int i = std::clamp(static_cast<int>(t), 0, n - 2);
			const double f = t - i;
			auto way = [&](auto get) { const double p0 = get(this->cut[std::max(i - 1, 0)]), p1 = get(this->cut[i]), p2 = get(this->cut[i + 1]), p3 = get(this->cut[std::min(i + 2, n - 1)]); return p1 + .5 * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0))); };
			return LoftCut{way([](const LoftCut &q) { return q.x; }), way([](const LoftCut &q) { return q.z; }), way([](const LoftCut &q) { return q.wide; }), way([](const LoftCut &q) { return q.up; }), way([](const LoftCut &q) { return q.down; })};
		};
		double a = 0, b = n - 1;
		const bool falls = this->cut.front().x > this->cut.back().x;
		for (int i = 0; i < 40; i++) { const double m = (a + b) / 2; ((slice(m).x > x) == falls ? a : b) = m; }
		return slice((a + b) / 2);
	}
	Painting Paints(double step = .16) const
	{
		Painting p;
		p.step = step;
		p.on = [body = *this](double x, double z, double k, V3 *out) {
			const LoftCut q = body.At(x), a = body.At(x - .05), b = body.At(x + .05);
			const double high = z > q.z ? q.up : q.down, t = std::clamp((z - q.z) / std::max(.01, high), -.985, .985), y = q.wide * std::sqrt(1 - t * t);
			if (out) *out = Norm({-(b.wide - a.wide) / .1 * std::sqrt(1 - t * t), k * std::sqrt(1 - t * t) / std::max(.05, q.wide), t / std::max(.05, high)});
			return V3{x, k * y, z};
		};
		return p;
	}
	void Skin(Shape &s, int sides, const SafeFunction<Paint(V3)> &paint) const { std::vector<LoftCut> up = this->cut; if (up.front().x > up.back().x) std::reverse(up.begin(), up.end()); Loft(s, up, sides, paint); }
};

/** Round window with a rim. */
void Porthole(Shape &s, const Painting &on, double x, double z, double r, const Paint &rim) { Painting a = on; a.lift = .022; a.Spot(s, {x, z, 0}, r * 1.22, r * 1.22, rim); a.lift = .036; a.Spot(s, {x, z, 0}, r, r, Pane); }
void Flower(Shape &s, const Painting &on, double x, double z, double r, const Paint &petals)
{
	Painting a = on; a.lift = .018;
	for (int i = 0; i < 5; i++) a.Spot(s, {x + r * .62 * std::cos(i * 2 * Pi / 5 + .3), z + r * .62 * std::sin(i * 2 * Pi / 5 + .3), 0}, r * .44, r * .44, petals, 0, 10);
	a.lift = .026; a.Spot(s, {x, z, 0}, r * .32, r * .32, Gold, 0, 10);
}
/** Flat star in the plane y = 0, that looks along y. */
void Star(Shape &s, V3 at, double r, double k, const Paint &p)
{
	for (int i = 0; i < 10; i++) {
		auto tip = [&](int n) { const double a = Pi / 2 + n * Pi / 5, q = n % 2 ? r * .45 : r; return at + V3{q * std::cos(a), 0, q * std::sin(a)}; };
		const V3 n{0, k, 0}; Facing(s, at, tip(i), tip(i + 1), tip(i + 1), n, n, n, n, p);
	}
}
void Bow(Shape &s, V3 at, double size, const Paint &p)
{
	for (double k : {1.0, -1.0}) {
		std::vector<V3> loop; for (int i = 0; i <= 14; i++) { const double a = Pi * (i / 7.0 - 1); loop.push_back(at + V3{0, k * (.28 + .28 * std::cos(a)) * size, (.08 + .14 * std::sin(-a)) * size}); }
		s.Tube(loop, .045 * size, .045 * size, 6, p);
		const V3 end[] = {at, at + V3{.12 * size, k * .20 * size, -.10 * size}, at + V3{.30 * size, k * .34 * size, -.18 * size}};
		s.Tube(end, .045 * size, .035 * size, 6, p);
	}
	s.Blob(at, {.09 * size, .10 * size, .08 * size}, 8, p);
}

/** Round window, coin or cap that looks along `out`. */
void Disc(Shape &s, V3 at, V3 out, double r, const Paint &rim, const Paint &face)
{
	Frame f; f.o = s.at.At(at); f.z = s.at.Way(Norm(out)); f.y = Norm(Cross(f.z, std::abs(f.z.x) < .9 ? V3{1, 0, 0} : V3{0, 1, 0})); f.x = Cross(f.y, f.z);
	const Placed placed(s, f);
	s.Lathe({0, 0, -.03}, {{r * 1.18, 0}, {r * 1.18, .06}, {r * 1.02, .09}, {r, .07}}, 24, rim);
	s.Lathe({0, 0, -.02}, {{r, .07}, {r * .6, .085}, {0, .09}}, 20, face);
}
/** Doors in a round side: the frame, a dark opening and a step. The leaves are pieces of their own. */
void Porch(Shape &s, double m, double k, double half, double in, double out, double low, double high)
{
	const auto slab = [&](double wide, double y0, double y1, double z0, double z1, const Paint &p, double round) { s.Box({m - wide, std::min(k * y0, k * y1), z0}, {m + wide, std::max(k * y0, k * y1), z1}, p, round); };
	slab(half, in, out, low, high + .02, Ink, .02); slab(half + .06, in, out + .01, high, high + .10, Gold, .02); slab(half + .04, in - .1, out + .025, low - .08, low, Wooden, .01);
}

/** Wheels of painted wood for tracks: radius .5 and the usual distance between the rails. */
void Axle(Shape &s)
{
	s.Bar({0, -.70, 0}, {0, .70, 0}, .07, .07, 10, Iron);
	for (double k : {1.0, -1.0}) {
		Frame f = AlongY(s.at.Moved({0, 0, 0}));
		if (k < 0) f = AlongY(s.at.Turned(Pi));
		const Placed wheel(s, f);
		s.Lathe({0, 0, .68}, {{0, 0}, {.545, 0}, {.545, .03}, {.50, .05}, {.50, .15}, {.44, .17}, {.40, .15}, {0, .15}}, 36, Enamel);
		s.Lathe({0, 0, .83}, {{.36, 0}, {.36, .012}, {.27, .012}, {.27, 0}}, 32, Milk);
		for (int i = 0; i < 6; i++) { const double a = i * Pi / 3; s.Blob({.17 * std::cos(a), .17 * std::sin(a), .83}, {.045, .045, .02}, 8, Milk); }
		s.Lathe({0, 0, .83}, {{.09, 0}, {.09, .05}, {.05, .08}, {0, .08}}, 14, Gold);
	}
}

/** Frame of two of them, 2 m apart: a plank on each side, with a bolt at each wheel. */
void Bogie(Shape &s)
{
	for (double k : {1.0, -1.0}) {
		s.Box({-1.30, std::min(k * .92, k * .99), .43}, {1.30, std::max(k * .92, k * .99), .57}, Wooden, .02);
		for (double x : {-1.0, 1.0}) s.Blob({x, k * .99, .50}, {.09, .05, .09}, 12, Gold);
	}
	s.Box({-.22, -.95, .60}, {.22, .95, .98}, Wooden.Times(.8), .03);
}

/** Wheel for roads: a button with a tyre around it. 1 m high. */
void Wheel(Shape &s)
{
	const Placed wheel(s, AlongY(s.at));
	s.Lathe({0, 0, -.12}, {{.37, .01}, {.46, 0}, {.50, .04}, {.50, .20}, {.46, .24}, {.37, .23}}, 32, Rubber);
	for (double k : {1.0, -1.0}) {
		Frame f; f.o = {0, 0, k * .085};
		if (k < 0) { f.y = {0, -1, 0}; f.z = {0, 0, -1}; }
		ToyButton(s, f, .385, Milk, 28);
	}
}

/* ---- On rails: x forward from the middle, z = 0 the top of the rails. ---- */

void Teapot(Shape &s)
{
	constexpr double END = 6.0, BEAM = 5.55;
	Ends(s, END, BEAM, false);
	s.Box({-BEAM, -1.02, .98}, {BEAM, 1.02, 1.22}, Wooden, .03);
	/* A tray with a wavy edge. */
	s.Box({-5.50, -1.36, 1.22}, {5.50, 1.36, 1.31}, Milk, .03);
	for (double x = -5.25; x < 5.3; x += .42) for (double k : {1.0, -1.0}) s.Blob({x, k * 1.36, 1.26}, {.20, .10, .06}, 10, Enamel);
	/* Its belly. */
	const Round belly{{{-.98, 2.30, .75, .72, .70}, {-.70, 2.35, 1.12, 1.05, .88}, {.35, 2.42, 1.38, 1.30, 1.06}, {1.75, 2.45, 1.44, 1.36, 1.12}, {3.10, 2.42, 1.36, 1.28, 1.06}, {4.15, 2.35, 1.06, 1.00, .86}, {4.45, 2.32, .70, .68, .62}}};
	belly.Skin(s, 48, [](V3 p) { return p.z < 1.66 ? Milk : Enamel; });
	Painting on = belly.Paints();
	std::vector<V3> band; for (double x = -.7; x <= 4.11; x += .2) band.push_back({x, 2.02, .03}); on.Line(s, band, Gold);
	for (V3 &p : band) p.y = 3.02;
	on.Line(s, band, Gold);
	for (int i = 0; i < 4; i++) Flower(s, on, .10 + i * 1.12, 2.52, .34, i % 2 ? Milk : ToyPaint(1));
	for (int i = 0; i < 3; i++) { Painting leaf = on; leaf.lift = .016; leaf.Spot(s, {.66 + i * 1.12, 2.44, 0}, .15, .06, Made(Surface::Plain, 0x6FA85C, .5), .5, 10); leaf.Spot(s, {.66 + i * 1.12, 2.62, 0}, .13, .05, Made(Surface::Plain, 0x6FA85C, .5), -.6, 10); }
	for (double x : {.35, 3.1}) s.Box({x - .16, -.85, 1.28}, {x + .16, .85, 1.62}, Gold, .03);
	/* Lid and knob. */
	s.Lathe({1.75, 0, 3.66}, {{.86, 0}, {.92, .05}, {.90, .11}, {.70, .21}, {.36, .29}, {.12, .32}, {.10, .36}}, 36, Enamel);
	s.Lathe({1.75, 0, 3.66}, {{.93, .03}, {.96, .06}, {.93, .09}}, 36, Gold);
	s.Blob({1.75, 0, 4.09}, {.17, .17, .13}, 16, Gold);
	/* The spout is its chimney. */
	const V3 spout[] = {{3.85, 0, 2.05}, {4.35, 0, 2.05}, {4.75, 0, 2.30}, {5.00, 0, 2.75}, {5.12, 0, 3.25}, {5.32, 0, 3.68}, {5.52, 0, 3.90}};
	s.Tube(spout, .46, .20, 24, Enamel);
	{ Frame f = s.at.Moved({5.52, 0, 3.90}).Tipped(.72); const Placed lip(s, f); s.Lathe({0, 0, -.03}, {{.19, 0}, {.25, .02}, {.25, .08}, {.17, .10}, {.14, .04}, {0, .02}}, 24, Gold); }
	HeadLamp(s, {5.0, 0, 1.36}, 1);
	/* The cab is a cup, with a saucer for a roof. */
	Hull cab; cab.step = .2;
	cab.levels = {{1.31, -1.25, -4.15, 1.12, .7}, {1.55, -1.12, -4.28, 1.24, .8}, {2.20, -1.02, -4.38, 1.32, .8}, {3.12, -.98, -4.42, 1.36, .8}};
	cab.Skin(s, [](double z) { return z < 1.55 ? Gold : z < 2.12 ? Enamel : Milk; });
	for (double k : {1.0, -1.0}) for (double x : {-3.62, -2.52}) cab.Window(s, k, x, x + .86, 2.25, 2.98, .22, Gold);
	cab.EndWindow(s, true, -.55, .55, 2.25, 2.98, .22, Gold);
	for (double k : {1.0, -1.0}) cab.EndWindow(s, false, k > 0 ? .62 : -1.02, k > 0 ? 1.02 : -.62, 2.40, 2.98, .15, Gold);
	Hull roof; roof.step = .3; roof.levels = {{3.12, -.96, -4.68, 1.40, .9}, {3.20, -.88, -4.82, 1.48, .95}, {3.27, -.90, -4.80, 1.46, .95}}; roof.Top(.42, 1.0, 6);
	roof.Skin(s, [](double z) { return z < 3.21 ? Gold : Enamel; });
	s.Lathe({-2.7, 0, 3.67}, {{.55, 0}, {.55, .05}, {.40, .09}, {0, .10}}, 24, Milk);
	/* Handle, and sugar for the fire. */
	const V3 handle[] = {{-4.36, 0, 2.92}, {-4.85, 0, 3.10}, {-5.38, 0, 2.90}, {-5.55, 0, 2.40}, {-5.35, 0, 1.92}, {-4.90, 0, 1.68}, {-4.28, 0, 1.72}};
	s.Tube(handle, .13, .11, 14, Gold);
	Random r(9511);
	for (int i = 0; i < 9; i++) for (double k : {1.0, -1.0}) { const double x = -5.25 + (i % 3) * .30, y = k * (.62 + (i / 3 % 2) * .30), z = 1.31 + (i / 6) * .26, a = r.In(-.2, .2); const Placed cube(s, s.at.Moved({x, y, z}).Turned(a)); s.Box({-.13, -.13, 0}, {.13, .13, .25}, Milk, .025); }
}

void BiscuitCoach(Shape &s)
{
	constexpr double END = 8.0, BEAM = 7.55;
	Ends(s, END, BEAM, false); Under(s, BEAM, 5.3);
	Hull tin; tin.step = 1;
	tin.levels = {{1.20, 7.66, -7.66, 1.36, .40}, {1.30, 7.72, -7.72, 1.42, .45}, {3.22, 7.72, -7.72, 1.42, .45}};
	tin.Skin(s, [](double z) { return z < 1.31 ? Gold : Enamel; });
	tin.Band(s, 1.98, 3.02, .012, Milk); tin.Band(s, 1.92, 1.99, .02, Gold); tin.Band(s, 3.01, 3.08, .02, Gold);
	const Paint baked = Made(Surface::Plain, 0xD99A4E, .75), crust = Made(Surface::Plain, 0xB97234, .8);
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < 6; i++) {
			/* Each window is a biscuit with a bite of glass: wavy at its edge. */
			const double x = -5.0 + i * 2.0;
			for (int j = 0; j < 20; j++) { const double a = j * Pi / 10, cx = x + .66 * std::copysign(std::pow(std::abs(std::cos(a)), .55), std::cos(a)), cz = 2.50 + .44 * std::copysign(std::pow(std::abs(std::sin(a)), .55), std::sin(a)); s.Blob({cx, k * 1.43, cz}, {.09, .035, .09}, 8, j % 5 == 0 ? crust : baked); }
			tin.Side(s, k, x - .66, x + .66, 2.06, 2.94, .2, .03, baked);
			tin.Side(s, k, x - .54, x + .54, 2.16, 2.84, .15, .045, Pane);
			if (i < 5) { const double m = x + 1; const Paint icing = ToyPaint(i + (k > 0 ? 0 : 3)); s.Blob({m, k * 1.43, 2.50}, {.17, .05, .17}, 14, icing); s.Blob({m, k * 1.455, 2.50}, {.07, .04, .07}, 10, Milk); }
			Star(s, {x, k * 1.436, 1.62}, .17, k, Gold);
		}
		for (double x : {-6.65, 6.65}) { tin.Side(s, k, x - .46, x + .46, 1.34, 3.04, .2, .03, Gold); tin.Side(s, k, x - .40, x + .40, 1.40, 2.98, .16, .042, Enamel); tin.Side(s, k, x - .28, x + .28, 2.10, 2.84, .12, .055, Pane); s.Blob({x - .27, k * 1.455, 1.90}, {.04, .04, .04}, 8, Gold); s.Box({x - .4, k > 0 ? 1.34 : -1.50, .78}, {x + .4, k > 0 ? 1.50 : -1.34, .84}, Wooden, .01); }
	}
	for (bool back : {false, true}) tin.EndWindow(s, back, -.38, .38, 2.10, 2.90, .14, Gold);
	/* The lid, with a rolled edge and a raised picture of what was in it. */
	Hull lid; lid.step = 1;
	lid.levels = {{3.10, 7.78, -7.78, 1.47, .5}, {3.16, 7.80, -7.80, 1.49, .5}, {3.42, 7.78, -7.78, 1.47, .5}, {3.48, 7.70, -7.70, 1.40, .5}, {3.52, 7.45, -7.45, 1.16, .4}, {3.60, 7.35, -7.35, 1.06, .35}};
	lid.Skin(s, [](double z) { return z < 3.17 ? Gold : Enamel; });
	s.Box({-7.0, -.72, 3.58}, {7.0, .72, 3.615}, Milk, .01);
	for (int i = 0; i < 7; i++) {
		const double x = -5.7 + i * 1.9;
		s.Lathe({x, 0, 3.60}, {{.58, 0}, {.60, .05}, {.54, .10}, {0, .12}}, 26, baked);
		if (i % 2) for (int j = 0; j < 7; j++) s.Blob({x + (j ? .34 * std::cos(j * Pi / 3) : 0), j ? .34 * std::sin(j * Pi / 3) : 0, 3.71}, {.055, .055, .035}, 8, Made(Surface::Plain, 0x5A3420, .5));
		else { s.Lathe({x, 0, 3.70}, {{.36, 0}, {.38, .04}, {.28, .08}, {0, .09}}, 22, ToyPaint(i)); }
	}
}

/** @param end Half of its length. */
void ButtonTub(Shape &s, double end, double pivot)
{
	const double beam = end - .42, L = end - .70;
	Ends(s, end, beam, false); Under(s, beam, pivot);
	auto shape = [L](double grow) { Hull h; h.step = .5; h.levels = {{1.18, L + grow, -L - grow, 1.18 + grow, .55}, {2.75, L + .22 + grow, -L - .22 - grow, 1.42 + grow, .62}}; return h; };
	const Hull out = shape(0), in = shape(-.09);
	/* Staves: upright boards, each with a tone of its own. */
	Random r(9531);
	for (double k : {1.0, -1.0}) {
		std::vector<double> ts;
		for (double x = L - .4; x > -L + .39; x -= .3) ts.push_back(out.OnSide(x, 2.0));
		std::vector<double> all; for (double t = 0; t < 2; t += .125) all.push_back(t);
		for (double t : ts) if (t > 2 && t < 3) all.push_back(t);
		for (double t = 3; t <= 5.001; t += .125) all.push_back(t);
		std::sort(all.begin(), all.end());
		for (size_t i = 0; i + 1 < all.size(); i++) {
			const double a = all[i] + .0, b = all[i + 1], m = (a + b) / 2;
			const Paint board = (i % 2 ? Hide : Hide.Times(.80)).Times(r.In(.94, 1.06));
			Facing(s, out.P(a, 1.18, k), out.P(b, 1.18, k), out.P(b, 2.75, k), out.P(a, 2.75, k), out.Out(a, 2, k), out.Out(b, 2, k), out.Out(b, 2, k), out.Out(a, 2, k), board);
			const V3 n = out.Out(m, 2, k) * -1.0, up{0, 0, 1};
			Facing(s, in.P(a, 1.30, k), in.P(b, 1.30, k), in.P(b, 2.75, k), in.P(a, 2.75, k), n, n, n, n, Wooden.Times(.6));
			Facing(s, in.P(a, 2.75, k), in.P(b, 2.75, k), out.P(b, 2.75, k), out.P(a, 2.75, k), up, up, up, up, Wooden);
		}
	}
	s.Box({-L + .15, -1.05, 1.20}, {L - .15, 1.05, 1.36}, Wooden.Times(.6), .01);
	for (double z : {1.42, 2.46}) out.Band(s, z, z + .10, .02, Gold);
	/* Buttons are sewn on its sides. */
	for (double k : {1.0, -1.0}) for (int i = 0, n = end > 6 ? 8 : 5; i < n; i++) {
		const double x = (i - (n - 1) / 2.0) * 1.7;
		Frame f; f.o = {x, k * 1.36, 1.98}; f.x = {1, 0, 0}; f.y = {0, 0, k > 0 ? -1.0 : 1.0}; f.z = {0, k, 0};
		ToyButton(s, f, .30, ToyPaint(i + (k > 0 ? 0 : 4)), 24);
	}
	/* Handles at its ends. */
	for (double k : {1.0, -1.0}) { const V3 ear[] = {{k * (L + .16), -.42, 2.40}, {k * (L + .30), -.34, 2.62}, {k * (L + .36), 0, 2.68}, {k * (L + .30), .34, 2.62}, {k * (L + .16), .42, 2.40}}; s.Tube(ear, .05, .05, 10, Gold); }
}

/** Key that winds up a toy. It turns around z. */
void Key(Shape &s)
{
	s.Bar({0, 0, -.1}, {0, 0, .34}, .075, .075, 12, Gold);
	s.Blob({0, 0, .36}, {.12, .10, .10}, 12, Gold);
	for (double k : {1.0, -1.0}) { std::vector<V3> loop; for (int i = 0; i <= 20; i++) { const double a = Pi * (1 + i / 10.0); loop.push_back({k * (.31 + .23 * std::cos(a)), 0, .44 + .21 * std::sin(a)}); } s.Tube(loop, .065, .065, 10, Gold); }
}

void TickTock(Shape &s)
{
	constexpr double END = 7.0, BEAM = 6.55;
	Ends(s, END, BEAM, false); Under(s, BEAM, 4.4);
	Hull tin; tin.step = .3;
	tin.levels = {{1.18, 6.42, -6.55, 1.22, .75}, {1.30, 6.50, -6.62, 1.30, .85}, {2.11, 6.45, -6.61, 1.30, .85}, {2.95, 6.40, -6.60, 1.30, .85}};
	tin.Top(.62, 1.05, 7);
	tin.Skin(s, [](double z) { return z < 1.31 ? Gold : z < 2.12 || z > 2.96 ? Enamel : Milk; });
	tin.Band(s, 2.08, 2.15, .015, Gold); tin.Band(s, 2.93, 3.00, .015, Gold);
	/* The works, behind glass on both sides. */
	for (double k : {1.0, -1.0}) {
		Disc(s, {-1.1, k * 1.30, 2.12}, {0, k, 0}, .66, Gold, Milk);
		const Placed on(s, k > 0 ? AlongY(s.at.Moved({-1.1, 1.355, 2.12})) : AlongY(s.at.Turned(Pi).Moved({1.1, 1.355, 2.12})));
		for (const auto &[x, y, r, n] : {std::tuple{.14, .10, .34, 14}, std::tuple{-.31, -.20, .19, 9}}) {
			s.Lathe({x, y, .0}, {{r, 0}, {r, .05}, {r * .72, .05}, {r * .72, .03}, {r * .3, .03}, {r * .3, .055}, {0, .055}}, 28, Gold);
			for (int i = 0; i < n; i++) { const double a = 2 * Pi * i / n; s.Blob({x + (r + .02) * std::cos(a), y + (r + .02) * std::sin(a), .025}, {.035, .035, .025}, 6, Gold); }
		}
	}
	for (double k : {1.0, -1.0}) {
		for (double x : {4.55, 3.45, 2.35, -3.15, -4.25, -5.35}) tin.Window(s, k, x - .40, x + .40, 2.24, 2.84, .18, Gold);
		for (double x = -5.9; x < 5.9; x += .62) if (std::abs(x + 1.1) > .95) Star(s, {x, k * 1.312, 1.72}, .15, k, static_cast<int>((x + 6) / .62) % 2 ? Milk : ToyPaint(1));
		/* Tabs that hold the tin together. */
		for (double x = -5.6; x < 5.7; x += 1.6) s.Box({x - .10, k > 0 ? 1.27 : -1.33, 1.26}, {x + .10, k > 0 ? 1.33 : -1.27, 1.36}, Gold, .01);
		RoundLamp(s, {6.44, k * .62, 1.70}, .17, .16, Gold, Light); RoundLamp(s, {-6.62, k * .62, 1.70}, .09, .08, Gold, vehicle::Red, true);
	}
	tin.EndWindow(s, false, -.95, -.06, 2.22, 2.86, .20, Gold); tin.EndWindow(s, false, .06, .95, 2.22, 2.86, .20, Gold);
	tin.EndWindow(s, true, -.5, .5, 2.22, 2.86, .20, Gold);
	s.Blob({6.52, 0, 1.70}, {.10, .20, .20}, 16, ToyPaint(0));
	s.Lathe({-1.1, 0, 3.52}, {{.42, 0}, {.42, .06}, {.24, .12}, {.15, .14}, {0, .14}}, 24, Gold);
	for (double x : {4.0, 1.4, -4.4}) s.Blob({x, 0, 3.58}, {.30, .30, .12}, 16, Milk);
}

void Nutcracker(Shape &s)
{
	constexpr double END = 8.0, BEAM = 7.55;
	const Paint skin = Made(Surface::Plain, 0xF3C9A0, .5), hair = Made(Surface::Cloth, 0xFBF6EA, .95), hat = Made(Surface::Plain, 0x2A2730, .45);
	Ends(s, END, BEAM, false); Under(s, BEAM, 5.0);
	/* His coat is the hood over the engine. */
	Hull coat; coat.step = 1;
	coat.levels = {{1.20, 4.9, -7.45, 1.34, .35}, {2.86, 4.9, -7.45, 1.34, .35}}; coat.Top(.42, .8, 6, .4);
	coat.Skin(s, [](double z) { return z < 1.42 ? Gold : Enamel; });
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < 7; i++) {
			const double x = 3.9 - i * 1.32;
			coat.Side(s, k, x - .46, x + .46, 2.44, 2.54, .05, .02, Gold); coat.Side(s, k, x - .46, x + .46, 1.72, 1.82, .05, .02, Gold);
			coat.Side(s, k, x - .05, x + .05, 1.72, 2.54, .05, .025, Gold);
			for (double z : {1.77, 2.49}) for (double u : {-.48, .48}) s.Blob({x + u, k * 1.36, z}, {.10, .05, .10}, 12, Gold);
		}
		/* The cab at his back, below the epaulettes. */
		coat.Window(s, k, -6.9, -6.1, 2.05, 2.72, .14, Gold); coat.Side(s, k, -5.85, -5.2, 1.44, 2.80, .1, .03, Milk);
		s.Blob({4.55, k * 1.02, 3.02}, {.46, .34, .16}, 18, Gold); for (int i = 0; i < 9; i++) { const double a = Pi * i / 8 - Pi / 2; s.Bar({4.55 + .42 * std::sin(a), k * (1.04 + .30 * std::cos(a)), 3.0}, {4.55 + .46 * std::sin(a), k * (1.06 + .34 * std::cos(a)), 2.72}, .035, .04, 6, Gold); }
	}
	coat.EndWindow(s, true, -.5, .5, 2.05, 2.72, .15, Gold);
	for (double x : {2.6, 0.0, -2.6}) { s.Lathe({x, 0, 3.24}, {{.55, 0}, {.55, .10}, {.45, .16}, {0, .17}}, 24, Milk); s.Lathe({x, 0, 3.40}, {{.22, 0}, {.22, .05}, {0, .06}}, 14, Gold); }
	/* Head: his eyes are the windscreen. */
	Hull head; head.step = .2; head.levels = {{1.20, 7.30, 4.92, 1.18, .55}, {1.50, 7.42, 4.92, 1.24, .6}, {3.02, 7.42, 4.92, 1.24, .6}};
	head.Skin(s, [&](double) { return skin; });
	Hull shako; shako.step = .3; shako.levels = {{2.96, 7.52, 4.80, 1.33, .7}, {3.10, 7.56, 4.76, 1.36, .72}, {4.02, 7.38, 4.86, 1.26, .7}}; shako.Top(.10, .2, 3);
	shako.Skin(s, [&](double z) { return z < 3.12 ? Gold : hat; }); shako.Band(s, 3.82, 3.95, .02, Gold);
	Star(s, {6.15, 1.345, 3.46}, .28, 1, Gold); Star(s, {6.15, -1.345, 3.46}, .28, -1, Gold);
	Disc(s, {7.52, 0, 3.46}, {1, 0, .1}, .26, Gold, Enamel);
	for (double k : {1.0, -1.0}) {
		Disc(s, {7.42, k * .46, 2.56}, {1, 0, 0}, .28, Milk, Pane); s.Beam({7.47, k * .20, 2.92}, {7.40, k * .80, 2.95}, {0, 0, 1}, .10, .09, hair, .03);
		head.Window(s, k, 5.55, 6.35, 2.22, 2.84, .2, Gold); s.Blob({7.42, k * .74, 2.12}, {.05, .16, .13}, 14, ToyPaint(7));
		const V3 beard[] = {{7.50, k * .04, 2.06}, {7.52, k * .34, 1.98}, {7.45, k * .62, 2.04}, {7.36, k * .78, 2.20}}; s.Tube(beard, .10, .03, 10, hair);
		for (double z : {2.0, 2.3, 2.6, 2.86}) s.Blob({5.10, k * 1.22, z}, {.24, .12, .20}, 12, hair);
		RoundLamp(s, {7.36, k * .86, 1.36}, .15, .14, Gold, Light);
	}
	s.Blob({7.50, 0, 2.28}, {.16, .13, .16}, 16, ToyPaint(0));
	s.Box({7.36, -.52, 1.52}, {7.46, .52, 1.90}, Ink, .03); for (int i = 0; i < 6; i++) s.Box({7.44, -.45 + i * .15 + .012, 1.68}, {7.50, -.45 + (i + 1) * .15 - .012, 1.86}, Milk, .01);
	for (int i = 0; i < 7; i++) s.Blob({7.42, -.45 + i * .15, 1.50 - .05 * std::cos((i - 3) * .5)}, {.10, .10, .17}, 10, hair);
}

void Zipper(Shape &s)
{
	/* A coat with a zip on each side. It looks the same from both ends. */
	constexpr double END = 9.0, BEAM = 8.45;
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .9, true), lining = Made(Surface::Cloth, 0xF6E8CB, .95), tape = Made(Surface::Cloth, 0x2F3440, .9);
	Ends(s, END, BEAM, false); Under(s, BEAM, 5.8);
	Hull b; b.step = .12;
	b.levels = {{.98, 8.10, -8.10, 1.22, 1.1}, {1.25, 8.50, -8.50, 1.40, 1.25}, {1.75, 8.55, -8.55, 1.42, 1.3}, {3.10, 7.25, -7.25, 1.28, 1.2}}; b.Top(.52, .95, 7, 2.0);
	b.Skin(s, [&](double z) { return z < 1.76 ? lining : cloth; });
	b.Band(s, 1.64, 1.88, .012, tape);
	/* Teeth, one from above and one from below. */
	for (double k : {1.0, -1.0}) for (int i = 0; i < 90; i++) { const double x = -7.12 + i * .16, z = i % 2 ? 1.80 : 1.72; s.Box({x - .05, k > 0 ? 1.42 : -1.475, z - .055}, {x + .05, k > 0 ? 1.475 : -1.42, z + .055}, Gold, .012); }
	for (double e : {1.0, -1.0}) {
		const bool back = e < 0;
		b.EndWindow(s, back, -1.35, 1.35, 2.10, 2.92, .25, Gold);
		/* The slider hangs on the nose, between the lamps. */
		s.Box({e * 8.62 - .10, -.26, 1.52}, {e * 8.62 + .06, .26, 1.98}, Gold, .05);
		const V3 pull[] = {{e * 8.70, 0, 1.60}, {e * 8.78, 0, 1.45}, {e * 8.76, 0, 1.22}}; s.Tube(pull, .05, .09, 10, Gold);
		for (double k : {1.0, -1.0}) RoundLamp(s, {e * 8.42, k * .74, 1.42}, .14, .14, Gold, Light, back);
	}
	const Painting on = PaintingOn(b);
	for (double k : {1.0, -1.0}) {
		for (double x : {-5.6, -2.8, 0.0, 2.8, 5.6}) { b.Side(s, k, x - .62, x + .62, 2.16, 2.78, .15, .015, cloth.Times(.72)); b.Side(s, k, x - .54, x + .54, 2.22, 2.72, .12, .03, x == 0 ? Gold : Pane); }
		s.Blob({0, k * 1.45, 2.48}, {.16, .05, .16}, 14, Milk);
		for (double x : {-1.4, 1.4}) for (int i = 0; i < 2; i++) { Frame f; f.o = {x, k * 1.42, 2.28 + i * .42}; f.y = {0, 0, k > 0 ? -1.0 : 1.0}; f.z = {0, k, 0}; ToyButton(s, f, .13, ToyPaint(1), 16); }
	}
	std::vector<V3> seam; for (int i = 0; i < 38; i++) seam.push_back({-5.55 + i * .30, 0, 0}); for (size_t i = 0; i < seam.size(); i++) for (double k : {1.0, -1.0}) s.Box({seam[i].x - .09, k * .55 - .015, 3.53}, {seam[i].x + .09, k * .55 + .015, 3.60}, Milk, .005);
	/* A hanger loop, like in every coat. */
	const V3 loop[] = {{.5, 0, 3.58}, {.32, 0, 3.78}, {-.32, 0, 3.78}, {-.5, 0, 3.58}}; s.Tube(loop, .05, .05, 8, Milk);
}

/** Chest for a train. `treasure`: of dark boards, with gold bands and a high lid. */
void Chest(Shape &s, double end, double pivot, bool treasure)
{
	const double beam = end - .45, L = end - .32;
	Ends(s, end, beam, false); Under(s, beam, pivot);
	const Paint board = treasure ? Made(Surface::Wood, 0x8A5A34, .7) : Wooden;
	for (int i = 0; i < 4; i++) { const double z = 1.20 + i * .36; const Paint p = !treasure && (i == 1 || i == 2) ? Hide : board.Times(i % 2 ? .92 : 1.05); s.Box({-L, -1.36, z}, {L, 1.36, z + .355}, p, .02); }
	/* The lid. */
	const double foot = 2.70, rise = treasure ? .98 : .34;
	const std::vector<V3> arc = Arc(1.42, foot, rise, 14);
	Sheet(s, arc, -L - .04, L + .04, .08, treasure ? Hide : Hide, board);
	for (double k : {1.0, -1.0}) s.Plate(arc, k > 0 ? L - .10 : -L + .02, k > 0 ? L - .02 : -L + .10, treasure ? board : Milk);
	s.Box({-L - .05, -1.44, foot - .09}, {L + .05, 1.44, foot + .03}, Gold, .02);
	const int bands = treasure ? 6 : 2;
	for (int i = 0; i < bands; i++) {
		const double x = -L + .35 + i * (2 * L - .7) / (bands - 1);
		if (treasure) Sheet(s, Arc(1.45, foot, rise + .03, 14), x - .14, x + .14, .06, Gold, Gold);
		for (double k : {1.0, -1.0}) { s.Box({x - .14, k > 0 ? 1.34 : -1.40, 1.20}, {x + .14, k > 0 ? 1.40 : -1.34, foot}, Gold, .015); for (double z : {1.38, 1.92, 2.46}) s.Blob({x, k * 1.41, z}, {.05, .03, .05}, 8, Gold.Times(.7)); }
	}
	for (double k : {1.0, -1.0}) {
		if (treasure) for (double x : {-3.0, 0.0, 3.0}) { s.Box({x - .30, k > 0 ? 1.36 : -1.46, 2.18}, {x + .30, k > 0 ? 1.46 : -1.36, 2.84}, Gold, .05); s.Blob({x, k * 1.46, 2.56}, {.09, .02, .09}, 12, Ink); s.Box({x - .035, k > 0 ? 1.45 : -1.475, 2.30}, {x + .035, k > 0 ? 1.475 : -1.45, 2.54}, Ink, .005); }
		else for (int i = 0; i < 5; i++) {
			const double x = -3.2 + i * 1.6, y = k * 1.365;
			if (i % 2 == 0) Star(s, {x, y, 1.93}, .30, k, ToyPaint(i + 1)); else { Frame f; f.o = {x, y, 1.93}; f.y = {0, 0, k > 0 ? -1.0 : 1.0}; f.z = {0, k, 0}; ToyButton(s, f, .27, ToyPaint(i + 3), 22); }
		}
		/* Rope at the ends. */
		const V3 rope[] = {{k * L, -.55, 2.25}, {k * (L + .12), -.40, 1.98}, {k * (L + .16), 0, 1.88}, {k * (L + .12), .40, 1.98}, {k * L, .55, 2.25}}; s.Tube(rope, .06, .06, 9, Milk);
	}
}

/** Tray with pegs that hold what lies on it. The goods stand at `high`. */
void Tray(Shape &s, double end, double pivot, double high, double wide)
{
	const double beam = end - .45, L = end - .30;
	Ends(s, end, beam, false); Under(s, beam, pivot);
	s.Box({-L, -1.42, high - .20}, {L, 1.42, high - .04}, Enamel, .04);
	s.Box({-L + .08, -wide, high - .05}, {L - .08, wide, high}, Wooden, .01);
	for (double k : {1.0, -1.0}) {
		s.Box({-L, k > 0 ? 1.36 : -1.46, high - .16}, {L, k > 0 ? 1.46 : -1.36, high + .14}, Enamel, .04);
		const int n = static_cast<int>(L * 2 / 2.1);
		for (int i = 0; i <= n; i++) {
			/* Clothes pegs: two halves with a spring. */
			const double x = -L + .35 + i * (2 * L - .7) / n;
			for (double u : {-.075, .075}) s.Beam({x + u * 1.3, k * 1.41, high - .02}, {x + u * .8, k * 1.41, high + 1.15}, {1, 0, 0}, .11, .11, Wooden, .02);
			const V3 a{x - .16, k * 1.41, high + .52}, b{x + .16, k * 1.41, high + .52}; s.Bar(a, b, .075, .075, 10, Made(Surface::Metal, 0xC9CED2, .25));
		}
		for (double x = -L + 1.4; x < L - 1; x += 2.1) Star(s, {x, k * 1.466, high - .01}, .11, k, Milk);
		const V3 ear[] = {{k * L, -.5, high}, {k * (L + .02), -.42, high + .28}, {k * (L + .02), .42, high + .28}, {k * L, .5, high}}; s.Tube(ear, .055, .055, 9, Gold);
	}
}

void PaintPots(Shape &s)
{
	constexpr double END = 5.2, BEAM = 4.78;
	const Paint tin = Made(Surface::Metal, 0xD4D8DA, .25);
	Ends(s, END, BEAM, false); Under(s, BEAM, 2.9);
	s.Box({-4.7, -1.34, 1.18}, {4.7, 1.34, 1.32}, Wooden, .02);
	Random r(9561);
	for (int i = 0; i < 3; i++) {
		const double x = -3.12 + i * 3.12, z = 1.32; const Paint wet = Made(Surface::Plain, i == 0 ? 0xE9566A : i == 1 ? 0xF5B93A : 0x5A8FE0, .18);
		s.Lathe({x, 0, z}, {{1.26, 0}, {1.30, .05}, {1.26, .10}, {1.26, .42}}, 36, tin);
		s.Lathe({x, 0, z}, {{1.265, .42}, {1.27, 1.36}}, 36, Enamel);
		s.Lathe({x, 0, z}, {{1.26, 1.36}, {1.26, 1.78}, {1.32, 1.82}, {1.32, 1.92}, {1.22, 1.95}, {1.16, 1.90}}, 36, tin);
		s.Lathe({x, 0, z}, {{1.17, 1.86}, {1.0, 1.93}, {0, 1.95}}, 32, wet);
		/* Paint that ran over the edge. */
		for (int j = 0; j < 15; j++) { const double a = j * 2 * Pi / 15 + r.Around(.12), low = z + r.In(.85, 1.5), c = std::cos(a), q = std::sin(a); const V3 run[] = {{x + 1.12 * c, 1.12 * q, z + 1.93}, {x + 1.33 * c, 1.33 * q, z + 1.95}, {x + 1.35 * c, 1.35 * q, z + 1.80}, {x + 1.29 * c, 1.29 * q, low}}; s.Tube(run, .11, .08, 8, wet); s.Blob(run[3], {.10, .10, .14}, 10, wet); }
		for (double k : {1.0, -1.0}) { s.Blob({x, k * 1.30, z + 1.62}, {.09, .06, .09}, 10, Gold); Star(s, {x, k * 1.29, z + .72}, .24, k, Milk); }
		std::vector<V3> wire; for (int j = 0; j <= 14; j++) { const double a = Pi * j / 14; wire.push_back({x - .62 * std::sin(a), 1.36 * std::cos(a), z + 1.62 + .62 * std::sin(a)}); } s.Tube(wire, .03, .03, 7, Gold);
	}
}

void PaintBarrels(Shape &s)
{
	constexpr double END = 7.5, BEAM = 7.05;
	Ends(s, END, BEAM, false); Under(s, BEAM, 5.0);
	s.Box({-6.95, -1.28, 1.18}, {6.95, 1.28, 1.32}, Wooden, .02);
	for (int i = 0; i < 4; i++) {
		const double x = -5.22 + i * 3.48; const Paint wet = Made(Surface::Plain, i == 0 ? 0x4FB3A6 : i == 1 ? 0xE9566A : i == 2 ? 0xF5B93A : 0xA66FD0, .18);
		{
			const Placed lying(s, AlongX(s.at.Moved({x - 1.62, 0, 2.72})));
			s.Lathe({0, 0, 0}, {{0, .06}, {1.18, .06}, {1.22, 0}, {1.30, 0}, {1.32, .06}, {1.30, .14}}, 36, wet);
			s.Lathe({0, 0, 0}, {{1.30, .14}, {1.33, .9}, {1.36, .96}, {1.33, 1.02}}, 36, Enamel);
			s.Lathe({0, 0, 0}, {{1.33, 1.02}, {1.33, 2.22}}, 36, Milk);
			s.Lathe({0, 0, 0}, {{1.33, 2.22}, {1.36, 2.28}, {1.33, 2.34}, {1.30, 3.10}}, 36, Enamel);
			s.Lathe({0, 0, 0}, {{1.30, 3.10}, {1.32, 3.18}, {1.30, 3.24}, {1.22, 3.24}, {1.18, 3.18}, {0, 3.18}}, 36, wet);
		}
		/* A splash of what is in it, on both sides. */
		for (double k : {1.0, -1.0}) { Disc(s, {x, k * 1.32, 2.72}, {0, k, 0}, .36, wet, wet); for (int j = 0; j < 9; j++) { const double a = j * 2 * Pi / 9; s.Blob({x + .50 * std::cos(a), k * 1.32, 2.72 + (j % 2 ? .50 : .42) * std::sin(a)}, {.09, .035, .09}, 8, wet); } }
		s.Lathe({x, 0, 4.03}, {{.28, 0}, {.28, .10}, {.12, .13}, {0, .14}}, 18, Gold);
		for (double u : {-1.0, 1.0}) for (double k : {1.0, -1.0}) s.Beam({x + u, k * .45, 1.32}, {x + u, k * 1.22, 1.96}, {1, 0, 0}, .22, .16, Wooden.Times(.85), .03);
	}
}

void CreamCoach(Shape &s)
{
	/* A cake on wheels: two layers with cream between them, icing that runs down, and cherries. */
	constexpr double END = 9.9, BEAM = 9.45;
	const Paint sponge = Made(Surface::Plain, 0xE9B873, .85), cream = Made(Surface::Plain, 0xFFF6E2, .5), cherry = Made(Surface::Plain, 0xD2263A, .2), icing = Made(Surface::Plain, 0xFFFFFF, .3, true);
	Ends(s, END, BEAM, false); Under(s, BEAM, 6.6);
	Hull cake; cake.step = 1; cake.levels = {{1.18, 9.55, -9.55, 1.36, .5}, {1.30, 9.62, -9.62, 1.40, .55}, {3.20, 9.62, -9.62, 1.40, .55}}; cake.Top(.42, .5, 6);
	cake.Skin(s, [&](double z) { return z < 1.31 ? Gold : z < 3.05 ? sponge : icing; });
	cake.Band(s, 1.78, 1.98, .02, cream); cake.Band(s, 1.31, 1.42, .03, icing);
	Random r(9571);
	for (double k : {1.0, -1.0}) {
		for (double x = -9.0; x < 9.1; x += .36) { const double low = r.In(.10, .24); s.Blob({x, k * 1.40, 3.10}, {.185, .06, low}, 10, icing); }
		for (int i = 0; i < 8; i++) { const double x = -6.3 + i * 1.8; cake.Window(s, k, x - .56, x + .56, 2.10, 2.82, .24, cream); if (i < 7) { s.Blob({x + .9, k * 1.41, 1.60}, {.10, .04, .10}, 10, cherry); } }
		for (double x : {-8.3, 8.3}) { cake.Side(s, k, x - .46, x + .46, 1.34, 2.96, .2, .03, cream); cake.Side(s, k, x - .40, x + .40, 1.40, 2.90, .16, .042, icing); cake.Side(s, k, x - .27, x + .27, 2.12, 2.74, .12, .055, Pane); }
	}
	for (bool back : {false, true}) { cake.EndWindow(s, back, -.38, .38, 2.10, 2.82, .14, cream); for (int i = -3; i <= 3; i++) s.Blob({(back ? -1 : 1) * 9.60, i * .30, 3.08}, {.07, .16, .15 + .04 * (i & 1)}, 10, icing); }
	for (int i = 0; i < 10; i++) {
		const double x = -8.1 + i * 1.8; s.Lathe({x, 0, 3.58}, {{.44, 0}, {.42, .09}, {.33, .12}, {.32, .20}, {.22, .24}, {.18, .31}, {0, .34}}, 14, cream); s.Blob({x, 0, 4.0}, {.17, .17, .16}, 14, cherry);
		for (double k : {1.0, -1.0}) s.Blob({x + .9, k * .75, 3.60}, {.19, .19, .10}, 12, cream);
	}
	for (int i = 0; i < 120; i++) { const double x = r.In(-9, 9), y = r.In(-.85, .85), a = r.In(0, 3); const V3 d{.055 * std::cos(a), .055 * std::sin(a), 0}; s.Bar(V3{x, y, 3.625} - d, V3{x, y, 3.625} + d, .018, .018, 5, ToyPaint(r.Below(8))); }
}

/* ---- On roads: x = 0 is the nose, z = 0 the road. ---- */

void Boot(Shape &s)
{
	/* The foot is the bonnet, and people sit in the leg. */
	const Round foot{{{-.10, 1.02, .42, .30, .34}, {-.32, 1.08, .82, .58, .50}, {-1.00, 1.14, 1.14, .86, .56}, {-2.00, 1.18, 1.20, 1.04, .60}, {-3.00, 1.22, 1.18, 1.36, .64}, {-3.90, 1.30, 1.18, 1.70, .70}, {-4.60, 1.30, 1.16, 1.80, .70}}};
	foot.Skin(s, 40, [](V3 p) { return p.x > -1.15 - .25 * (p.z - 1.2) ? Hide.Times(.72) : Hide; });
	Hull leg; leg.step = .2;
	leg.levels = {{.70, -3.55, -8.62, 1.17, .85}, {1.40, -3.62, -8.60, 1.19, .85}, {2.40, -3.62, -8.48, 1.20, .85}, {3.18, -3.50, -8.56, 1.21, .85}};
	leg.Skin(s, [](double) { return Hide; });
	Hull sole; sole.step = .25;
	sole.levels = {{.40, -.06, -8.62, 1.17, .85}, {.44, -.02, -8.68, 1.20, .85}, {.70, -.02, -8.70, 1.21, .85}, {.76, -.05, -8.66, 1.18, .85}};
	sole.Skin(s, [](double z) { return z > .69 ? Milk : Rubber; });
	s.Box({-8.5, -1.05, .40}, {-.6, 1.05, .74}, Rubber, .02);
	const Painting toe = foot.Paints(), side = PaintingOn(leg, .2);
	/* Seams, always two beside each other. */
	auto seam = [&](const Painting &on, std::vector<V3> path) { for (size_t i = 0; i + 1 < path.size(); i++) { const V3 a = Mix(path[i], path[i + 1], .15), b = Mix(path[i], path[i + 1], .75); const V3 one[] = {{a.x, a.y, .014}, {b.x, b.y, .014}}; on.Line(s, one, Gold); } };
	for (double off : {0.0, .09}) { std::vector<V3> cap, back; for (int i = 0; i <= 9; i++) cap.push_back({-1.20 - off - .25 * (i * .10 - .3), .86 + i * .11, 0}); for (int i = 0; i <= 14; i++) back.push_back({-7.55 - off * 1.2 + .25 * std::sin(i * .22), .82 + i * .11, 0}); seam(toe, cap); seam(side, back); }
	/* Laces over the instep, from ring to ring. */
	const Paint lace = Milk;
	V3 last[2];
	for (int i = 0; i < 5; i++) {
		const double x = -1.62 - i * .42; const LoftCut q = foot.At(x); const double t = .86, y = q.wide * std::sqrt(1 - t * t), z = q.z + q.up * t, high = q.z + q.up;
		for (double k : {1.0, -1.0}) { s.Blob({x, k * y, z + .01}, {.075, .06, .06}, 10, Gold); }
		if (i > 0) for (int n = 0; n < 2; n++) { const double k = n ? -1 : 1; const V3 to{x, k * y, z + .05}, over[] = {last[1 - n], {x + .21, 0, high + .01}, to}; s.Tube(over, .032, .032, 7, lace); }
		last[0] = {x, y, z + .05}; last[1] = {x, -y, z + .05};
		if (i == 4) Bow(s, {x - .05, 0, high + .08}, 1.0, lace);
	}
	/* Fur around the top, and a roof of cloth with a patch. */
	Hull fur; fur.step = .2; fur.levels = {{3.10, -3.46, -8.60, 1.24, .9}, {3.18, -3.34, -8.72, 1.32, .95}, {3.36, -3.32, -8.74, 1.34, .95}, {3.46, -3.42, -8.64, 1.26, .9}};
	const Paint wool = Made(Surface::Cloth, 0xF6EBD6, .95);
	fur.Skin(s, [&](double) { return wool; });
	Random r(9541);
	for (double k : {1.0, -1.0}) for (double t = .1; t < 5; t += .13) { const V3 p = fur.P(t, 3.28, k); s.Blob(p, {.10, .10, r.In(.09, .13)}, 8, wool.Times(r.In(.93, 1.05))); }
	Hull top; top.step = .4; top.levels = {{3.42, -3.55, -8.50, 1.12, .8}}; top.Top(.20, .7, 5); top.Skin(s, [](double) { return Hide.Times(.85); });
	/* Loop at the back to pull it on. */
	const V3 loop[] = {{-8.52, 0, 2.55}, {-8.70, 0, 2.75}, {-8.72, 0, 3.05}, {-8.55, 0, 3.22}}; for (double y : {-.1, 0.0, .1}) { std::vector<V3> l(loop, loop + 4); for (V3 &p : l) p.y = y; s.Tube(l, .055, .055, 7, Gold); }
	/* Windows and doors. */
	leg.EndWindow(s, false, -.72, .72, 2.62, 3.08, .14, Gold);
	for (double x : {-5.25, -6.30, -7.35}) for (double k : {1.0, -1.0}) leg.Window(s, k, x - .42, x + .42, 2.05, 2.92, .22, Gold);
	leg.Window(s, 1, -4.62, -3.96, 2.05, 2.92, .20, Gold);
	Doorway(s, leg, -1, -4.30, .80, .52, 2.36);
	leg.EndWindow(s, true, -.5, .5, 2.15, 2.85, .2, Gold);
	for (double k : {1.0, -1.0}) { RoundLamp(s, {-.42, k * .60, 1.30}, .15, .16, Gold, Light); RoundLamp(s, {-8.66, k * .72, 1.02}, .08, .06, Gold, vehicle::Red, true); }
}

/** A cube of a box of blocks, with a picture on its sides. */
void Block(Shape &s, V3 low, V3 high, int paint, int picture)
{
	const Paint p = ToyPaint(paint), q = Milk;
	s.Box(low, high, p, .05);
	const V3 m = (low + high) * .5; const double r = std::min(high.x - low.x, high.z - low.z) * .34;
	for (double k : {1.0, -1.0}) {
		const double y = k > 0 ? high.y : low.y;
		if (picture == 1) Star(s, {m.x, y + k * .006, m.z}, r * 1.1, k, q);
		else if (picture == 2) for (int i = 0; i < 24; i++) { auto at = [&](int n, double d) { const double a = n * Pi / 12; return V3{m.x + d * std::cos(a), y + k * .006, m.z + d * std::sin(a)}; }; const V3 n{0, k, 0}; Facing(s, at(i, r * .55), at(i, r), at(i + 1, r), at(i + 1, r * .55), n, n, n, n, q); }
	}
}

void BlockTruck(Shape &s)
{
	s.Box({-7.72, -.52, .60}, {-.35, .52, .90}, Wooden, .03);
	for (double y : {-.36, .36}) s.Box({-7.70, y - .09, .74}, {-2.9, y + .09, .99}, Wooden.Times(.8), .02);
	/* Bonnet, mudguards and bumper. */
	Block(s, {-1.18, -.74, .78}, {-.16, .74, 1.62}, 0, 1);
	for (double k : {1.0, -1.0}) {
		std::vector<V3> arch; for (int i = 0; i <= 10; i++) { const double a = Pi * i / 10; arch.push_back({-1.45 + .68 * std::cos(a), k * .97, .52 + .66 * std::sin(a)}); }
		for (size_t i = 0; i + 1 < arch.size(); i++) s.Beam(arch[i], arch[i + 1], {0, 1, 0}, .34, .09, ToyPaint(1), .02);
		RoundLamp(s, {-.14, k * .52, 1.30}, .13, .10, Gold, Light);
		RoundLamp(s, {-7.72, k * .42, .78}, .06, .05, Gold, vehicle::Red, true);
	}
	s.Box({-.20, -1.02, .52}, {-.04, 1.02, .74}, ToyPaint(3), .04);
	for (int i = 0; i < 4; i++) s.Box({-.165, -.33 + i * .18, .90}, {-.13, -.21 + i * .18, 1.48}, Milk, .01);
	/* The cab: a block, four round pillars with glass between them, and a roof. */
	Block(s, {-2.84, -1.10, .84}, {-1.22, 1.10, 1.82}, 3, 2);
	for (double x : {-2.68, -1.38}) for (double y : {-.94, .94}) s.Bar({x, y, 1.82}, {x, y, 2.62}, .10, .10, 14, ToyPaint(1));
	s.Box({-2.66, -.92, 1.84}, {-1.40, .92, 2.60}, Pane, .02);
	s.Box({-2.98, -1.18, 2.60}, {-1.08, 1.18, 2.80}, Hide, .05);
	{ std::vector<V3> half; for (int i = 0; i <= 14; i++) { const double a = Pi * i / 14; half.push_back({0, 1.02 * std::cos(a), 2.80 + .42 * std::sin(a)}); } s.Plate(half, -2.80, -1.26, ToyPaint(6)); }
	s.Bar({-1.55, 0, 3.20}, {-1.55, 0, 3.34}, .12, .12, 14, ToyPaint(0));
	for (double k : {1.0, -1.0}) { s.Bar({-1.30, k * 1.05, 1.78}, {-1.22, k * 1.26, 2.02}, .025, .025, 8, Gold); s.Blob({-1.22, k * 1.26, 2.12}, {.04, .11, .13}, 14, ToyPaint(5)); }
}

/** Half of the centipede tram, 9.8 m long, with its nose at x = 0. The other half is the same one turned around. */
void Centipede(Shape &s)
{
	/* Rings, with a waist between them. The last one ends flat at the joint. */
	std::vector<LoftCut> cut;
	auto add = [&](double x, double z, double wide, double up, double down) { cut.push_back({x, z, wide, up, down}); };
	add(-.03, 1.55, .22, .24, .24); add(-.22, 1.55, .74, .82, .66); add(-.70, 1.60, 1.08, 1.22, 1.02); add(-1.35, 1.62, 1.17, 1.38, 1.20); add(-2.00, 1.60, 1.08, 1.24, 1.14);
	constexpr double FIRST = 2.36, LENGTH = 2.44;
	for (int i = 0; i < 3; i++) { const double x = -FIRST - i * LENGTH; add(x, 1.55, .98, 1.10, 1.08); add(x - .42, 1.62, 1.14, 1.38, 1.24); add(x - LENGTH / 2, 1.64, 1.17, 1.48, 1.28); add(x - LENGTH + .42, 1.62, 1.14, 1.38, 1.24); }
	add(-9.66, 1.55, 1.02, 1.16, 1.10);
	const Round body{cut};
	auto ring = [&](double x) { return x > -FIRST ? 0 : 1 + static_cast<int>((-x - FIRST) / LENGTH); };
	body.Skin(s, 40, [&](V3 p) { const int n = ring(p.x); return n == 0 ? Second(Made(Surface::Plain, 0xF8ECD2, .5)) : n % 2 ? Hide : Hide.Times(.72); });
	const Painting on = body.Paints(.14);
	for (int i = 0; i < 3; i++) {
		const double m = -FIRST - (i + .5) * LENGTH;
		const bool door = i != 1;
		if (door) for (double k : {1.0, -1.0}) Porch(s, m, k, .62, 1.0, 1.215, .42, 2.44);
		if (!door) for (double x : {-.48, .48}) Porthole(s, on, m + x, 1.98, .36, Gold);
		for (double x : {-.62, 0.0, .62}) if (!door) { Painting dot = on; dot.Spot(s, {m + x, 1.12, 0}, .13, .13, ToyPaint(1), 0, 14); }
		/* Little boots on both sides. */
		for (double x : {-.55, .55}) for (double k : {1.0, -1.0}) { if (door) continue; s.Blob({m + x + .05, k * .98, .28}, {.24, .16, .17}, 12, ToyPaint(0)); s.Bar({m + x, k * .95, .30}, {m + x, k * .92, .66}, .10, .12, 10, ToyPaint(0)); }
	}
	s.Box({-6.75, -.55, 3.0}, {-5.3, .55, 3.13}, Wooden, .03); // The pantograph stands on it.
	{
		/* Its eyes are the windscreen, and the lamps are its cheeks. */
		for (double k : {1.0, -1.0}) {
			s.Blob({-.42, k * .48, 2.18}, {.26, .40, .44}, 26, Bright.Times(1.05)); s.Blob({-.24, k * .44, 2.18}, {.16, .28, .32}, 22, Pane); s.Blob({-.10, k * .36, 2.30}, {.035, .07, .08}, 10, Bright);
			RoundLamp(s, {-.17, k * .62, 1.42}, .14, .12, Gold, Light);
			s.Blob({-.42, k * .86, 1.66}, {.10, .16, .12}, 12, ToyPaint(7));
			const V3 feeler[] = {{-1.15, k * .45, 2.80}, {-1.00, k * .62, 3.10}, {-.72, k * .74, 3.24}}; s.Tube(feeler, .035, .03, 8, Ink); s.Blob(feeler[2], {.12, .12, .12}, 14, ToyPaint(1));
		}
		std::vector<V3> smile; for (int i = -7; i <= 7; i++) smile.push_back({-.17 - .0062 * i * i, i * .055, 1.30 + .0040 * i * i}); s.Tube(smile, .03, .03, 7, Ink);
		s.Blob({-.03, 0, 1.68}, {.08, .11, .09}, 14, ToyPaint(0));
		for (double k : {1.0, -1.0}) { Shape side; for (double x : {-1.55}) { Painting p = on; p.lift = .022; p.Spot(side, {x, 2.05, 0}, .38, .44, Gold); p.lift = .036; p.Spot(side, {x, 2.05, 0}, .30, .36, Pane); } for (const Triangle &t : side.triangles) if (t.p[0].y * k > 0) s.Tri(t.p[0], t.p[1], t.p[2], t.n[0], t.n[1], t.n[2], t.paint); }
	}
}

/** Wheel of a button with a tyre, that lies along y. */
void ButtonWheel(Shape &s, V3 at, double r, const Paint &p)
{
	{ const Placed tyre(s, AlongY(s.at.Moved(at))); const double w = std::max(.08, r * .30); s.Lathe({0, 0, -w}, {{r * .7, 0}, {r * .94, 0}, {r, w * .4}, {r, w * 1.6}, {r * .94, w * 2}, {r * .7, w * 2}, {r * .7, 0}}, 22, Rubber); }
	for (double k : {1.0, -1.0}) { Frame f; f.o = at + V3{0, k * r * .16, 0}; f.y = {0, 0, k > 0 ? -1.0 : 1.0}; f.z = {0, k, 0}; ToyButton(s, f, r * .74, p, 20); }
}

void Quack(Shape &s)
{
	const Paint yellow = Made(Surface::Plain, 0xF9CB3B, .35), beak = Made(Surface::Plain, 0xF08A2C, .35);
	const Round body{{{-10.92, 2.70, .10, .12, .12}, {-10.55, 2.55, .42, .30, .34}, {-9.9, 2.05, .82, .62, .80}, {-9.0, 1.70, 1.08, .98, .98}, {-7.5, 1.55, 1.18, 1.22, .98}, {-5.0, 1.52, 1.20, 1.38, .98}, {-2.8, 1.55, 1.18, 1.40, .98}, {-1.4, 1.55, 1.06, 1.20, .92}, {-.55, 1.55, .72, .78, .72}, {-.22, 1.55, .20, .24, .24}}};
	body.Skin(s, 40, [&](V3) { return yellow; });
	const Painting on = body.Paints(.14);
	/* The swimming ring in the colour of the company. */
	{ std::vector<V3> ring; for (int i = 0; i <= 48; i++) { const double a = 2 * Pi * i / 48, c = std::cos(a), q = std::sin(a); ring.push_back({-5.35 + 4.55 * std::copysign(std::pow(std::abs(c), .62), c), 1.10 * std::copysign(std::pow(std::abs(q), .5), q), .88}); }
	  for (int i = 0; i < 48; i += 4) { const std::span<const V3> part(ring.data() + i, 5); s.Tube(part, .27, .27, 14, i / 4 % 3 == 1 ? Milk : Hide); } }
	for (int i = 0; i < 4; i++) Porthole(s, on, -4.9 - i * 1.12, 2.02, .36, Gold);
	Porthole(s, on, -2.05, 2.02, .30, Gold);
	Porch(s, -3.45, -1, .50, .9, 1.23, .52, 2.36);
	/* Wings, and feathers on the tail. */
	for (double k : {1.0, -1.0}) { for (int i = 0; i < 3; i++) s.Blob({-7.3 - i * .55, k * (1.13 - i * .05), 1.40 + i * .06}, {.95 - i * .15, .10, .26 - i * .04}, 18, yellow.Times(.88)); }
	/* Head. The windscreen is a pair of goggles below it. */
	s.Blob({-1.62, 0, 3.02}, {1.02, .94, .92}, 36, yellow); s.Blob({-1.75, 0, 2.45}, {.95, .86, .7}, 28, yellow);
	{ const V3 curl[] = {{-1.9, 0, 3.86}, {-2.05, 0, 4.05}, {-2.3, 0, 4.06}}; s.Tube(curl, .09, .03, 8, yellow); }
	s.Blob({-.52, 0, 2.98}, {.48, .56, .13}, 24, beak); s.Blob({-.62, 0, 2.80}, {.38, .46, .09}, 20, beak.Times(.8));
	for (double k : {1.0, -1.0}) {
		s.Blob({-1.02, k * .58, 3.34}, {.16, .16, .22}, 18, Bright); s.Blob({-.92, k * .62, 3.36}, {.10, .11, .15}, 14, Ink); s.Blob({-.84, k * .62, 3.43}, {.03, .04, .045}, 8, Bright);
		Disc(s, {-.60, k * .42, 1.98}, {.88, k * .30, .32}, .33, Gold, Pane);
		RoundLamp(s, {-.40, k * .62, 1.30}, .14, .13, Gold, Light); RoundLamp(s, {-10.02, k * .55, 1.55}, .09, .10, Gold, vehicle::Red, true);
	}
	s.Box({-9.9, -.85, .45}, {-.9, .85, .85}, Rubber, .04);
}

void RollerSkate(Shape &s)
{
	/* A sports shoe: people sit in all of it. */
	const Round foot{{{-.10, 1.12, .40, .30, .34}, {-.34, 1.20, .84, .60, .48}, {-1.05, 1.30, 1.14, .92, .56}, {-2.10, 1.36, 1.20, 1.18, .60}, {-3.20, 1.40, 1.20, 1.50, .62}, {-4.30, 1.42, 1.18, 1.72, .64}, {-4.90, 1.42, 1.16, 1.76, .64}}};
	foot.Skin(s, 40, [](V3 p) { return p.x > -1.0 ? Hide : Milk; });
	Hull leg; leg.step = .25; leg.levels = {{.80, -4.0, -11.86, 1.18, .85}, {3.05, -4.2, -11.80, 1.19, .85}}; leg.Top(.26, .55, 6);
	leg.Skin(s, [](double z) { return z > 2.98 ? Hide : Milk; });
	Hull sole; sole.step = .25; sole.levels = {{.74, -.04, -11.90, 1.18, .8}, {.80, .0, -11.95, 1.21, .82}, {.98, .0, -11.95, 1.21, .82}, {1.04, -.04, -11.90, 1.18, .8}}; sole.Skin(s, [](double z) { return z > .97 ? Hide : ToyPaint(1); });
	const Painting side = PaintingOn(leg, .2);
	for (int i = 0; i < 3; i++) { const V3 swoosh[] = {{-10.9 + i * .42, 1.28, .10}, {-10.2 + i * .42, 1.90, .12}, {-9.75 + i * .42, 2.05, .02}}; side.Line(s, swoosh, i == 1 ? Hide : ToyPaint(1)); }
	/* Straps instead of laces. */
	for (int i = 0; i < 3; i++) { const double x = -2.05 - i * .72; const LoftCut q = foot.At(x); std::vector<V3> strap; for (int j = 0; j <= 16; j++) { const double a = Pi * (.13 + .74 * j / 16); strap.push_back({x, q.wide * std::cos(a) * 1.01, q.z + q.up * std::sin(a) * 1.01}); } for (size_t j = 0; j + 1 < strap.size(); j++) s.Beam(strap[j], strap[j + 1], {1, 0, 0}, .34, .05, i == 1 ? ToyPaint(1) : Hide, .01); s.Box({x - .14, -1.23, q.z + .40}, {x + .14, -1.05, q.z + .72}, Gold, .03); }
	leg.EndWindow(s, false, -.85, .85, 2.90, 3.02, .04, Gold);
	for (double k : {1.0, -1.0}) { Disc(s, {-1.02, k * .62, 1.94}, {.75, k * .40, .62}, .30, Gold, Pane); }
	for (double x : {-6.55, -7.75, -8.95, -10.15, -11.15}) for (double k : {1.0, -1.0}) leg.Window(s, k, x - (x < -11 ? .28 : .50), x + (x < -11 ? .28 : .50), 2.18, 2.88, .16, Hide);
	leg.Window(s, 1, -5.85, -4.95, 2.18, 2.88, .16, Hide); leg.EndWindow(s, true, -.6, .6, 2.10, 2.88, .2, Hide);
	Doorway(s, leg, -1, -5.35, 1.0, .86, 2.72);
	/* Plate with the wheels, and the brake in front. */
	s.Box({-11.5, -.78, .50}, {-.9, .78, .76}, Made(Surface::Metal, 0xC9CED2, .25), .04); s.Blob({-.55, 0, .50}, {.38, .34, .24}, 18, ToyPaint(0));
	for (double k : {1.0, -1.0}) { RoundLamp(s, {-.24, k * .62, 1.36}, .13, .13, Gold, Light); RoundLamp(s, {-11.88, k * .74, 1.30}, .09, .07, Gold, vehicle::Red, true); }
}

/** Front of a small van: a bonnet, a cab with windows all around and lamps. Its body begins behind `x1`. */
void VanFront(Shape &s, double x1, double high, const Paint &paint, const Paint &trim)
{
	Hull nose; nose.step = .2; nose.levels = {{.55, -.12, x1, .86, .35}, {.95, -.06, x1, .92, .4}}; nose.Top(.42, .5, 6, .8); nose.Skin(s, [&](double) { return paint; });
	Hull cab; cab.step = .2; cab.levels = {{.60, -1.02, x1 - .1, .96, .3}, {1.30, -1.02, x1 - .1, .98, .3}, {high - .25, -1.38, x1 - .1, .92, .3}}; cab.Top(.25, .4, 5); cab.Skin(s, [&](double) { return paint; });
	cab.EndWindow(s, false, -.72, .72, 1.42, high - .34, .14, trim); for (double k : {1.0, -1.0}) { cab.Window(s, k, x1 + .02, -1.52, 1.42, high - .34, .12, trim); RoundLamp(s, {-.01, k * .60, .98}, .15, .20, Gold, Light); }
	s.Box({-.12, -.92, .48}, {-.02, .92, .62}, trim, .03); for (int i = 0; i < 5; i++) s.Box({-.075, -.32 + i * .15, .70}, {-.04, -.28 + i * .15, 1.12}, trim, .008);
	s.Box({x1 - .2, -.55, .48}, {-.4, .55, .72}, Rubber, .03);
}

void Envelope(Shape &s)
{
	constexpr double X0 = -2.30, X1 = -6.34, Z0 = .82, Z1 = 2.78, H = 1.0;
	VanFront(s, X0, 2.30, Hide, Milk);
	s.Box({X1, -H, Z0}, {X0, H, Z1}, Sheet1, .05); s.Box({X1 + .05, -.55, .55}, {X0, .55, .84}, Rubber, .02);
	const double m = (X0 + X1) / 2;
	for (double k : {1.0, -1.0}) {
		const double y = k * (H + .006); const V3 n{0, k, 0};
		/* Red and blue edges, as on a letter that goes far. */
		const int N = 14; const double w = (X0 - X1 - .16) / N;
		for (int i = 0; i < N; i++) for (double z : {Z0 + .06, Z1 - .18}) { const double x = X1 + .08 + i * w; Facing(s, {x, y, z}, {x + w * .55, y, z}, {x + w * .75, y, z + .12}, {x + w * .20, y, z + .12}, n, n, n, n, i % 2 ? ToyPaint(3) : ToyPaint(0)); }
		if (k > 0) {
			/* Its back: the flap with a seal. */
			for (double d : {1.0, -1.0}) { s.Bar({m + d * 1.85, y, Z1 - .24}, {m, y, Z0 + .92}, .025, .025, 5, Hide); s.Bar({m + d * 1.85, y, Z0 + .24}, {m + d * .45, y, Z0 + .92}, .018, .018, 5, Sheet1.Times(.75)); }
			Disc(s, {m, y, Z0 + .90}, n, .24, ToyPaint(0, .3), ToyPaint(0, .3)); Star(s, {m, y + .085, Z0 + .90}, .13, 1, Gold);
		} else {
			/* Its front: a stamp, the postmark and an address that nobody can read. */
			s.Box({X0 - .84, -H - .03, Z1 - .86}, {X0 - .26, -H, Z1 - .28}, Hide, .01); Star(s, {X0 - .55, -H - .034, Z1 - .57}, .19, -1, Milk);
			for (int i = 0; i < 3; i++) s.Box({m - 1.0 + i * .1, -H - .015, Z0 + .45 + i * .26}, {m + .9 - i * .3, -H, Z0 + .51 + i * .26}, Ink, .004);
			for (int i = 0; i < 3; i++) s.Box({X0 - 1.6, -H - .012, Z1 - .42 - i * .13}, {X0 - .9, -H, Z1 - .38 - i * .13}, Made(Surface::Plain, 0x8890A0, .8), .004);
		}
	}
	/* Doors at the back, and the point of the flap over the roof. */
	s.Box({X1 - .03, -.86, Z0 + .10}, {X1, .86, Z1 - .2}, Hide, .02); s.Box({X1 - .045, -.012, Z0 + .12}, {X1 - .02, .012, Z1 - .22}, Ink, .003); s.Box({X1 - .06, -.24, 1.55}, {X1 - .03, -.10, 1.70}, Gold, .01);
	s.Box({X1 + .2, -.95, Z1 - .01}, {X0 - .2, .95, Z1 + .04}, Hide, .02);
	for (double k : {1.0, -1.0}) RoundLamp(s, {X1 - .02, k * .84, .96}, .07, .05, Gold, vehicle::Red, true);
}

void Parcel(Shape &s)
{
	constexpr double X0 = -2.35, X1 = -7.74, Z0 = .78, Z1 = 3.0, H = 1.10;
	const Paint paper = Made(Surface::Plain, 0xC9975E, .85), string = Hide;
	VanFront(s, X0, 2.45, Hide, Milk);
	s.Box({X1, -H, Z0}, {X0, H, Z1}, paper, .05); s.Box({X1 + .05, -.6, .52}, {X0, .6, .80}, Rubber, .02);
	const double m = (X0 + X1) / 2;
	/* String around it, with a bow. */
	for (double k : {1.0, -1.0}) { s.Box({m - .10, k > 0 ? H : -H - .03, Z0}, {m + .10, k > 0 ? H + .03 : -H, Z1 + .02}, string, .01); s.Box({X1, k > 0 ? H : -H - .025, 1.80}, {X0, k > 0 ? H + .025 : -H, 2.0}, string, .01); }
	s.Box({m - .10, -H - .03, Z1}, {m + .10, H + .03, Z1 + .03}, string, .01); s.Box({X1 - .03, -.10, Z1}, {X0, .10, Z1 + .025}, string, .01);
	for (double k : {1.0, -1.0}) { std::vector<V3> loop; for (int i = 0; i <= 14; i++) { const double a = Pi * (i / 7.0 - 1); loop.push_back({m + .25 * k * std::sin(a), k * (.36 + .36 * std::cos(a)), Z1 + .22 + .16 * std::sin(-a)}); } s.Tube(loop, .07, .07, 9, string); } s.Blob({m, 0, Z1 + .16}, {.14, .14, .12}, 12, string);
	/* Folded ends of the paper, labels and arrows that say which side is up. */
	for (double k : {1.0, -1.0}) {
		const V3 n{0, k, 0}; const double y = k * (H + .006);
		s.Box({X1 + .35, k > 0 ? H : -H - .02, 2.25}, {X1 + 1.65, k > 0 ? H + .02 : -H, 2.80}, Milk, .006); for (int i = 0; i < 2; i++) s.Box({X1 + .5, k > 0 ? H + .015 : -H - .03, 2.40 + i * .18}, {X1 + 1.4 - i * .3, k > 0 ? H + .03 : -H - .015, 2.45 + i * .18}, Ink, .003);
		for (int i = 0; i < 2; i++) { const double x = X0 - .55 - i * .45; Facing(s, {x - .16, y, 1.35}, {x + .16, y, 1.35}, {x, y, 1.62}, {x, y, 1.62}, n, n, n, n, ToyPaint(0)); Facing(s, {x - .05, y, 1.05}, {x + .05, y, 1.05}, {x + .05, y, 1.36}, {x - .05, y, 1.36}, n, n, n, n, ToyPaint(0)); }
		s.Box({X1 + .5, k > 0 ? H : -H - .02, 1.05}, {X1 + 1.0, k > 0 ? H + .02 : -H, 1.55}, Hide, .006); Star(s, {X1 + .75, k * (H + .026), 1.30}, .16, k, Milk);
	}
	for (double k : {1.0, -1.0}) { s.Box({X1 - .03, k > 0 ? .03 : -1.0, Z0 + .1}, {X1, k > 0 ? 1.0 : -.03, Z1 - .15}, paper.Times(.88), .02); RoundLamp(s, {X1 - .02, k * .95, .92}, .07, .05, Gold, vehicle::Red, true); }
	s.Box({X1 - .05, -.10, 1.82}, {X1 - .02, .10, 1.98}, Gold, .01);
}

/** A crayon along x that points forward. */
void CrayonAt(Shape &s, V3 back, double length, double r, const Paint &p, bool up)
{
	const Placed placed(s, up ? s.at.Moved(back) : AlongX(s.at.Moved(back)));
	const double tip = r * 1.9, L = length - tip;
	s.Lathe({0, 0, 0}, {{0, 0}, {r * .95, 0}, {r, r * .1}, {r, L * .08}}, 20, p);
	s.Lathe({0, 0, 0}, {{r * 1.02, L * .08}, {r * 1.02, L * .14}}, 20, Ink); s.Lathe({0, 0, 0}, {{r * 1.02, L * .14}, {r * 1.02, L * .82}}, 20, p.Times(1.15)); s.Lathe({0, 0, 0}, {{r * 1.02, L * .82}, {r * 1.02, L * .88}}, 20, Ink);
	s.Lathe({0, 0, 0}, {{r, L * .88}, {r, L}, {r * .82, L + r * .05}, {r * .34, length - r * .1}, {r * .2, length}, {0, length}}, 20, p.Times(.9));
}

void CrayonTruck(Shape &s)
{
	/* The cab is a box of crayons. */
	Hull b; b.step = .3; b.levels = {{.55, -.04, -2.62, 1.18, .22}, {.62, .0, -2.66, 1.22, .25}, {2.62, .0, -2.66, 1.22, .25}, {2.98, -.42, -2.66, 1.18, .25}}; b.Top(.06, .1, 3); b.Skin(s, [](double z) { return z > 2.63 ? Hide.Times(.85) : Hide; });
	b.Band(s, .92, 1.06, .015, Milk); b.Band(s, 1.12, 1.16, .015, Milk);
	b.EndWindow(s, false, -1.0, 1.0, 1.72, 2.52, .15, Milk);
	for (double k : {1.0, -1.0}) { b.Window(s, k, -1.55, -.55, 1.72, 2.52, .15, Milk); b.Side(s, k, -1.65, -1.60, .75, 2.55, .01, .01, Ink); RoundLamp(s, {-.02, k * .88, .82}, .14, .11, Gold, Light); Star(s, {-2.15, k * 1.235, 1.42}, .26, k, Milk); s.Box({-1.55, k > 0 ? 1.0 : -1.30, .40}, {-.75, k > 0 ? 1.30 : -1.0, .48}, Wooden, .02); }
	for (int i = 0; i < 4; i++) s.Box({-.02, -.42 + i * .22, .68}, {.03, -.28 + i * .22, .88}, Milk, .01);
	/* Crayons stand behind it. */
	s.Box({-3.12, -1.10, .92}, {-2.66, 1.10, 1.9}, Milk, .04); s.Box({-3.13, -1.12, 1.25}, {-2.66, 1.12, 1.55}, Hide, .02);
	for (int i = 0; i < 5; i++) CrayonAt(s, {-2.89, -.86 + i * .43, 1.5}, i % 2 ? 2.05 : 2.25, .185, ToyPaint(i + (i > 1 ? 1 : 0)), true);
	for (double y : {-.38, .38}) s.Box({-6.2, y - .06, .62}, {-2.6, y + .06, .86}, Wooden, .015);
	s.Lathe({-4.8, 0, .86}, {{.55, 0}, {.55, .10}, {.4, .16}, {0, .16}}, 22, Iron);
}
void CrayonTrailer(Shape &s)
{
	/* One long crayon carries the deck. */
	CrayonAt(s, {-15.75, 0, .90}, 11.2, .27, ToyPaint(3), false);
	for (double x = -15.3; x < -4.5; x += 1.55) s.Box({x - .07, -1.12, 1.10}, {x + .07, 1.12, 1.21}, Wooden, .015);
	for (double x : {-12.45, -13.90}) { s.Bar({x, -.95, .5}, {x, .95, .5}, .06, .06, 10, Iron); for (double k : {1.0, -1.0}) s.Box({x - .09, k * .60 - .06, .5}, {x + .09, k * .60 + .06, 1.12}, Wooden, .015); }
	s.Box({-15.92, -1.15, .72}, {-15.80, 1.15, .96}, Milk, .03); for (int i = 0; i < 8; i++) s.Box({-15.93, -1.05 + i * .28, .76}, {-15.91, -.91 + i * .28, .92}, ToyPaint(0), .004);
	for (double k : {1.0, -1.0}) { RoundLamp(s, {-15.92, k * .98, .84}, .07, .05, Gold, vehicle::Red, true); s.Box({-6.95, k * .72 - .06, .42}, {-6.80, k * .72 + .06, 1.12}, Wooden, .012); }
}

void CottonReel(Shape &s)
{
	/* A reel with the driver stands at each end. */
	s.Box({-12.96, -1.10, .68}, {-.04, 1.10, .92}, Wooden, .05);
	for (double k : {1.0, -1.0}) { s.Bar({-11.9, k * 1.13, .80}, {-1.3, k * 1.13, .80}, .045, .045, 10, Second(Made(Surface::Metal, 0xD4D8DA, .2))); }
	for (double e : {1.0, -1.0}) {
		const double x = -6.5 + e * 5.12;
		s.Lathe({x, 0, .92}, {{1.10, 0}, {1.15, .05}, {1.15, .17}, {1.02, .24}}, 40, Wooden);
		/* Thread, wound in rows. */
		for (int i = 0; i < 7; i++) s.Lathe({x, 0, 1.14 + i * .10}, {{.98, 0}, {1.02, .03}, {1.02, .07}, {.98, .10}}, 36, i % 2 ? Hide : Hide.Times(.88));
		s.Lathe({x, 0, 1.84}, {{.95, 0}, {.95, .70}}, 36, Pane); for (int i = 0; i < 8; i++) { const double a = Pi / 8 + i * Pi / 4; s.Bar({x + .96 * std::cos(a), .96 * std::sin(a), 1.84}, {x + .96 * std::cos(a), .96 * std::sin(a), 2.54}, .06, .06, 8, Wooden); }
		for (int i = 0; i < 2; i++) s.Lathe({x, 0, 2.54 + i * .10}, {{.98, 0}, {1.02, .03}, {1.02, .07}, {.98, .10}}, 36, i ? Hide : Hide.Times(.88));
		s.Lathe({x, 0, 2.74}, {{1.02, 0}, {1.15, .07}, {1.15, .19}, {1.10, .24}, {.30, .25}, {.26, .15}, {0, .15}}, 40, Second(Wooden));
		RoundLamp(s, {-6.5 + e * 6.36, 0, 1.30}, .14, .16, Gold, Light, e < 0); s.Box({std::min(-6.5 + e * 6.3, -6.5 + e * 6.47), -.95, .55}, {std::max(-6.5 + e * 6.3, -6.5 + e * 6.47), .95, .72}, ToyPaint(0), .04);
	}
	s.Box({-1.95, -.5, 2.95}, {-1.05, .5, 3.06}, Wooden, .02);
}

void DrumTruck(Shape &s)
{
	/* A big drum lies on its side, so that its skin is the front. The driver looks through it. */
	constexpr double BACK = -2.62, FRONT = -.16, R = 1.20, Z = 1.86;
	for (double y : {-.38, .38}) s.Box({-8.32, y - .09, .70}, {-.4, y + .09, .98}, Wooden, .02);
	{
		const Placed drum(s, AlongX(s.at.Moved({BACK, 0, Z})));
		constexpr double L = FRONT - BACK;
		s.Lathe({0, 0, 0}, {{0, 0}, {R * .95, 0}, {R * .95, L}, {0, L}}, 48, Hide);
		for (double at : {.0, L - .24}) s.Lathe({0, 0, at}, {{R * .94, 0}, {R, .02}, {R, .22}, {R * .94, .24}}, 48, ToyPaint(0));
		s.Lathe({0, 0, L}, {{R * .92, -.01}, {R * .90, .03}, {0, .05}}, 48, Sheet1);
	}
	/* Rope that goes up and down between the rims, with a bead at each turn. */
	constexpr int N = 24;
	for (int i = 0; i < N; i++) {
		const auto at = [&](int n, double r) { const double a = 2 * Pi * n / N; return V3{n % 2 ? FRONT - .26 : BACK + .26, r * std::cos(a), Z + r * std::sin(a)}; };
		s.Bar(at(i, R * .975), at(i + 1, R * .975), .028, .028, 6, Milk, false); s.Blob(at(i, R * .98), {.07, .06, .06}, 10, Gold);
	}
	/* Windows, a door on each side, and a star below the windscreen. */
	const double skin = FRONT + .05;
	s.Box({skin - .02, -.80, Z + .02}, {skin + .03, .80, Z + .72}, Gold, .04); s.Box({skin + .01, -.72, Z + .09}, {skin + .045, .72, Z + .65}, Pane, .02); s.Box({skin + .03, -.03, Z + .06}, {skin + .06, .03, Z + .68}, Gold, .01);
	{ const Placed front(s, s.at.Moved({skin + .015, 0, Z - .44}).Turned(-Pi / 2)); Star(s, {0, 0, 0}, .34, 1, Hide); }
	for (double k : {1.0, -1.0}) {
		s.Box({-1.86, k * (R - .09) - .12, Z - .72}, {-.86, k * (R - .09) + .12, Z + .60}, ToyPaint(0), .04); s.Box({-1.72, k * R - .04, Z + .02}, {-1.00, k * R + .04, Z + .48}, Pane, .015); s.Blob({-1.66, k * (R + .035), Z - .18}, {.10, .03, .03}, 10, Gold);
		RoundLamp(s, {-.10, k * .96, .86}, .15, .13, Gold, Light); RoundLamp(s, {-8.36, k * .48, .78}, .07, .05, Gold, vehicle::Red, true);
		/* Mudguards, and a small drum as a tank for each side. */
		std::vector<V3> arch; for (int i = 0; i <= 10; i++) { const double a = Pi * i / 10; arch.push_back({-1.40 + .66 * std::cos(a), k * 1.02, .50 + .62 * std::sin(a)}); }
		for (size_t i = 0; i + 1 < arch.size(); i++) s.Beam(arch[i], arch[i + 1], {0, 1, 0}, .34, .08, ToyPaint(0), .02);
		{ const Placed tank(s, AlongX(s.at.Moved({-4.75, k * .86, .60}))); s.Lathe({0, 0, 0}, {{0, 0}, {.27, 0}, {.27, 1.0}, {0, 1.0}}, 26, Hide); for (double z : {.0, .88}) s.Lathe({0, 0, z}, {{.27, 0}, {.30, .01}, {.30, .11}, {.27, .12}}, 26, Gold); }
		/* Sticks stand behind the cab. One of them is the exhaust. */
		s.Bar({-2.74, k * .72, .95}, {-2.74, k * .72, 3.36}, .055, .045, 12, Wooden); s.Blob({-2.74, k * .72, 3.46}, {.10, .10, .15}, 16, Wooden);
	}
	s.Box({-.22, -1.04, .46}, {-.02, 1.04, .68}, Gold, .05); s.Box({-2.62, -.80, .56}, {-.3, .80, .82}, Rubber, .03);
	/* A cymbal on the roof is the hat of the horn. */
	s.Bar({-1.45, 0, Z + 1.1}, {-1.45, 0, Z + 1.44}, .03, .03, 8, Iron); s.Lathe({-1.45, 0, Z + 1.36}, {{.42, 0}, {.42, .015}, {.14, .05}, {.10, .11}, {0, .12}}, 28, Gold);
}

/** A tile that stands on its short side: its face looks along x of `f`, `wide` along y. Its spots are `low` and `high`. */
void Tile(Shape &s, const Frame &f, double wide, double tall, double thick, int low, int high, const Paint &spots)
{
	const Placed p(s, f);
	s.Box({-thick, -wide / 2, 0}, {0, wide / 2, tall}, Milk, .04);
	s.Box({-.01, -wide * .42, tall / 2 - .02}, {.012, wide * .42, tall / 2 + .02}, Ink, .004);
	const double cell = std::min(wide, tall / 2) * .27, r = cell * .36;
	for (int half = 0; half < 2; half++) {
		const int n = half ? high : low; const double z = tall * (half ? .75 : .25);
		const auto spot = [&](double y, double up) { s.Blob({.002, y * cell, z + up * cell}, {.018, r, r}, 8, spots); };
		if (n % 2) spot(0, 0);
		if (n > 1) { spot(-1, -1); spot(1, 1); }
		if (n > 3) { spot(-1, 1); spot(1, -1); }
		if (n > 5) { spot(-1, 0); spot(1, 0); }
	}
}
void DominoTruck(Shape &s)
{
	for (double y : {-.38, .38}) s.Box({-11.52, y - .10, .76}, {-.3, y + .10, 1.08}, Iron, .02);
	/* The cab: a box in the colour of the company between tiles. */
	s.Box({-2.72, -1.10, .62}, {-.10, 1.10, 2.78}, Hide, .10); s.Box({-2.60, -.8, .50}, {-.25, .8, .70}, Rubber, .03);
	s.Box({-.14, -1.19, .60}, {.0, 1.19, 1.62}, Milk, .05); // The lower half of a tile is the front.
	for (int i = 0; i < 3; i++) for (double z : {.86, 1.34}) s.Blob({.0, -.34 + i * .34, z}, {.022, .085, .085}, 14, ToyPaint(0));
	s.Box({-.14, -1.08, 1.68}, {-.06, 1.08, 2.68}, Ink, .05); s.Box({-.10, -1.00, 1.76}, {-.03, 1.00, 2.60}, Pane, .03);
	s.Box({-.20, -1.19, 2.68}, {.0, 1.19, 2.82}, Milk, .04);
	for (double k : {1.0, -1.0}) {
		RoundLamp(s, {.04, k * .84, 1.02}, .15, .10, Gold, Light); RoundLamp(s, {-11.54, k * .92, .82}, .08, .06, Gold, vehicle::Red, true);
		s.Box({-1.42, k * 1.09 - .03, 1.72}, {-.42, k * 1.09 + .03, 2.56}, Ink, .02); s.Box({-1.36, k * 1.12 - .02, 1.78}, {-.48, k * 1.12 + .02, 2.50}, Pane, .015);
		s.Bar({-1.32, k * 1.13, 1.50}, {-1.08, k * 1.13, 1.50}, .022, .022, 8, Gold);
		Tile(s, s.at.Moved({-2.12, k * 1.16, .74}).Turned(k * Pi / 2), .96, 1.94, .10, k > 0 ? 5 : 4, k > 0 ? 2 : 6, ToyPaint(1));
		s.Bar({-1.50, k * 1.08, .64}, {-1.50, k * 1.195, .64}, .56, .56, 28, Ink); // The dark arch behind its wheel.
		s.Bar({-.30, k * 1.08, 2.45}, {-.06, k * 1.30, 2.45}, .02, .02, 8, Iron); s.Box({-.10, k * 1.32 - .10, 2.02}, {-.03, k * 1.32 + .10, 2.50}, Ink, .02);
		/* Tiles that lie on their long side close the space between the wheels. */
		constexpr int SPOTS[2][3][2] = {{{3, 1}, {1, 4}, {4, 6}}, {{2, 2}, {2, 5}, {5, 3}}};
		for (int i = 0; i < 3; i++) Tile(s, s.at.Moved({-2.62 - i * 1.70 - .06, k * 1.16, .70}).Turned(k * Pi / 2).Rolled(-k * Pi / 2), .52, 1.62, .08, SPOTS[k > 0][i][0], SPOTS[k > 0][i][1], ToyPaint(i + 2));
	}
	/* On its roof they fall over, one after the other, and lead the wind over the load. */
	for (int i = 0; i < 5; i++) Tile(s, s.at.Moved({-1.02 - i * .40, 0, 2.77}).Tipped(-1.20 + i * .25), 1.72, .62 + i * .06, .09, i + 1, i % 3 + 2, ToyPaint(i > 1 ? i + 1 : i));
	s.Bar({-3.0, .95, .9}, {-3.0, .95, 1.22}, .05, .05, 10, Iron);
	s.Box({-11.56, -1.16, .70}, {-11.46, 1.16, .94}, Milk, .03); for (int i = 0; i < 7; i++) s.Blob({-11.56, -.60 + i * .2, .82}, {.015, .05, .05}, 10, Ink);
}

/* ---- On water. ---- */

void PaperBoat(Shape &s)
{
	/* Folded from one sheet: two sides that meet in points, and a peak in the middle that keeps off the rain. */
	constexpr double L = 11.9, HALF = 2.85, RIM = 1.75, TIP = 3.0, DECK = 1.02, LOW = -1.15;
	auto both = [&](V3 a, V3 b, V3 c, const Paint &p) { const V3 n = Norm(Cross(b - a, c - a)) * .01; s.Tri(a + n, b + n, c + n, p); s.Tri(a - n, c - n, b - n, p); };
	auto rim = [&](double x) { const double t = std::abs(x) / L; return V3{x, HALF * (1 - t), RIM + (TIP - RIM) * t * t}; };
	auto keel = [&](double x) { const double t = std::abs(x) / L; return V3{x * .78, 1.15 * (1 - t), LOW + (t > .75 ? (t - .75) * 3.2 : 0)}; };
	constexpr int N = 24;
	const Paint blue = Made(Surface::Plain, 0x9FC4DE, .8), red = Made(Surface::Plain, 0xE58A86, .8);
	for (double k : {1.0, -1.0}) for (int i = 0; i < N; i++) {
		auto at = [&](double u, double v) { const double x = -L + 2 * L * u; V3 p = Mix(keel(x), rim(x), v); p.y *= k; return p; };
		const double a = static_cast<double>(i) / N, b = static_cast<double>(i + 1) / N;
		/* The upper third is the folded edge, in the colour of the company. */
		for (const auto &[v0, v1, p] : {std::tuple{0.0, .40, Sheet1.Times(.93)}, std::tuple{.40, .70, Sheet1}, std::tuple{.70, 1.0, Tinted}}) {
			const V3 n = Norm(Cross(at(b, v0) - at(a, v0), at(a, v1) - at(a, v0))) * (k > 0 ? -1.0 : 1.0);
			Facing(s, at(a, v0), at(b, v0), at(b, v1), at(a, v1), n, n, n, n, p);
			const V3 in{0, -k * .07, 0};
			Facing(s, at(a, v0) + in, at(b, v0) + in, at(b, v1) + in, at(a, v1) + in, n * -1.0, n * -1.0, n * -1.0, n * -1.0, Sheet1.Times(.88));
		}
		{ const V3 up{0, 0, 1}, in{0, -k * .07, 0}; Facing(s, at(a, 1), at(b, 1), at(b, 1) + in, at(a, 1) + in, up, up, up, up, Sheet1); }
		/* Lines of a school book, and the red edge below the fold. */
		{ const V3 out{0, k * .012, 0}, n{0, k, 0}; const auto stripe = [&](double u0, double u1, double v0, double v1, const Paint &p) { Facing(s, at(u0, v0) + out, at(u1, v0) + out, at(u1, v1) + out, at(u0, v1) + out, n, n, n, n, p); }; if (i % 2 == 0 && i > 0) stripe(a, a + .0012, .44, .69, blue); for (double v : {.50, .60}) stripe(a, b, v, v + .008, blue); stripe(a, b, .69, .705, red); }
	}
	/* Deck, with benches along both ends. */
	for (int i = 0; i < N; i++) {
		auto wide = [&](double x) { const double z = std::clamp((DECK - keel(x).z) / (rim(x).z - keel(x).z), 0.0, 1.0); return Mix(keel(x), rim(x), z).y - .05; };
		const double a = -L * .86 + 2 * L * .86 * i / N, b = -L * .86 + 2 * L * .86 * (i + 1) / N; const V3 up{0, 0, 1};
		Facing(s, {a, -wide(a), DECK}, {b, -wide(b), DECK}, {b, wide(b), DECK}, {a, wide(a), DECK}, up, up, up, up, i % 2 ? ship::Teak : ship::Teak.Times(.92));
	}
	Random r(9551);
	for (double x : {-7.4, -6.1, -4.8, 4.8, 6.1}) SeatedRow(s, {x, 0, DECK}, HALF * (1 - std::abs(x) / L) - .45, x > 0 ? -1 : 1, r, .7);
	/* The peak is a tent over the cabin. */
	constexpr double PEAK = 5.1, FOOT = 3.9, OUT = 1.72;
	const V3 top0{.0, 0, PEAK};
	for (double k : {1.0, -1.0}) {
		const V3 a{-FOOT, k * .25, 2.0}, b{FOOT, k * .25, 2.0}, c{-1.6, k * OUT, 2.55}, d{1.6, k * OUT, 2.55}, in{0, -k * .06, -.03};
		for (const auto &[u, v, w, p] : {std::tuple{a, c, top0, Sheet1}, std::tuple{c, d, top0, Sheet1.Times(1.0)}, std::tuple{d, b, top0, Sheet1}}) { both(u, v, w, p); both(u + in, v + in, w + in, p.Times(.9)); }
		const V3 mid = (c + d) * .5; const V3 n = Norm(Cross(d - c, top0 - c)) * (k > 0 ? -1.0 : 1.0);
		/* A big round of the company on each side. */
		const V3 m = Mix(mid, top0, .38) + n * .02, u = Norm(d - c), v = Norm(top0 - mid);
		for (int i = 0; i < 24; i++) { auto at = [&](int j, double q) { const double t = j * Pi / 12; return m + u * (q * std::cos(t)) + v * (q * std::sin(t)); }; Facing(s, at(i, .0), at(i, .52), at(i + 1, .52), at(i + 1, .0), n, n, n, n, Tinted); Facing(s, at(i, .60), at(i, .68), at(i + 1, .68), at(i + 1, .60), n, n, n, n, Tinted); }
	}
	/* Cabin below it, made of a match box. */
	House cabin; cabin.x0 = -1.4; cabin.x1 = 1.4; cabin.half = 1.05; cabin.z = DECK; cabin.high = 1.5; cabin.window = 1.1; cabin.wide = .7; cabin.tall = .62; cabin.sill = .80; cabin.body = Hide; cabin.roof = Wooden; cabin.frame = Milk; cabin.lip = .12; cabin.round = .15;
	DeckHouse(s, cabin);
	/* A drinking straw is the mast. */
	s.Bar({2.6, 0, DECK}, {2.6, 0, DECK + 4.5}, .06, .06, 10, Milk);
	for (int i = 0; i < 9; i += 2) s.Bar({2.6, 0, DECK + i * .5 + .01}, {2.6, 0, DECK + i * .5 + .49}, .064, .064, 10, ToyPaint(0));
	s.Blob({2.6, 0, 5.62}, {.12, .12, .12}, 12, Light);
	s.Bar({-8.9, 0, DECK}, {-8.9, 0, 4.0}, .035, .03, 8, Wooden);
	both({-8.9, 0, 3.95}, {-8.9, 0, 3.25}, {-10.3, .12, 3.6}, Tinted);
	for (double k : {1.0, -1.0}) LifeRing(s, {-1.0, k * 1.22, DECK + .45}, k * Pi / 2, .26);
}

Painting OnKeel(const Keel &k, double step = .8) { Painting p; p.step = step; p.lift = .03; p.on = [k](double x, double z, double e, V3 *out) { if (out) *out = k.Out(x, z, e); return k.On(x, z, e); }; return p; }

/** Cup on a saucer, with windows. The tea is its roof. */
void Cup(Shape &s, V3 at, double r, double high, const Paint &body, const Paint &band, double way)
{
	s.Lathe(at, {{r * .55, 0}, {r * .95, .10}, {r * 1.08, .32}, {r * 1.10, .38}, {r * .95, .30}, {r * .5, .22}}, 48, Milk); s.Lathe(at, {{r * 1.085, .30}, {r * 1.125, .37}, {r * 1.085, .42}}, 48, Gold);
	const V3 foot = at + V3{0, 0, .22};
	s.Lathe(foot, {{r * .48, 0}, {r * .50, .25}, {r * .66, high * .16}, {r * .84, high * .36}, {r * .93, high * .55}}, 48, body);
	s.Lathe(foot, {{r * .93, high * .55}, {r * .985, high * .82}}, 48, band);
	s.Lathe(foot, {{r * .985, high * .82}, {r, high * .97}, {r * .985, high}, {r * .93, high * .97}, {r * .92, high * .84}}, 48, body);
	s.Lathe(foot, {{r * 1.0, high * .955}, {r * 1.02, high * .985}, {r * .985, high * 1.01}}, 48, Gold);
	s.Lathe(foot, {{r * .93, high * .885}, {0, high * .89}}, 40, Made(Surface::Plain, 0xB5652E, .15));
	for (int i = 0; i < 14; i++) { const double a = (i + .5) * Pi / 7; const V3 out{std::cos(a), std::sin(a), -.16}; if (way * out.x < -.95) continue; Disc(s, foot + V3{r * .957 * out.x, r * .957 * out.y, high * .685}, out, high * .085, Gold, Pane); }
	for (int i = 0; i < 9; i++) { const double a = (i + .5) * 2 * Pi / 9; const V3 out{std::cos(a), std::sin(a), -.7}; Disc(s, foot + V3{r * .81 * out.x, r * .81 * out.y, high * .33}, out, high * .05, Milk, i % 2 ? ToyPaint(1) : ToyPaint(0)); }
	const V3 ear[] = {foot + V3{way * r * .97, 0, high * .82}, foot + V3{way * r * 1.22, 0, high * .88}, foot + V3{way * r * 1.38, 0, high * .66}, foot + V3{way * r * 1.22, 0, high * .42}, foot + V3{way * r * .84, 0, high * .36}}; s.Tube(ear, r * .07, r * .07, 12, Gold);
}

void Teacup(Shape &s)
{
	const ShipPlan &p = PlanOf(Boat::Teacup);
	const Keel k{.length = 57.6, .beam = 10.6, .draught = 2.9, .edge = 3.2, .bow = .5, .stern = .5, .rake = .6, .over = 2.6, .fore = 13, .aft = 13, .closed = 1, .wall = .45, .full = .55};
	k.Skin(s, {.below = ToyPaint(2, .6), .line = Gold, .body = Milk, .top = Gold, .deck = Wooden, .boot = .4, .line_high = .2, .top_high = .3});
	const Painting on = OnKeel(k);
	for (int i = 0; i < 9; i++) { const double x = -20 + i * 5.0; Flower(s, on, x, 1.9, .72, i % 2 ? ToyPaint(1) : ToyPaint(0)); if (i < 8) for (double u : {-.7, .7}) on.Spot(s, {x + 2.5 + u, 1.9 + u * .25, 0}, .62, .24, Made(Surface::Plain, 0x6FA85C, .5), u * .8, 12); }
	DeckRails(s, k, -25.5, 25.5, 0, .9, Gold);
	Cup(s, {14.5, 0, 2.75}, 4.0, 4.9, Enamel, Milk, 1); Cup(s, {3.6, 0, 2.75}, 4.1, 5.6, Milk, Enamel, 1); Cup(s, {-8.2, 0, 2.75}, 4.2, 6.2, Enamel, Milk, -1);
	/* The captain steers from the sugar bowl on the middle cup. */
	s.Lathe({3.6, 0, 7.90}, {{2.3, 0}, {2.45, .25}, {2.4, .7}}, 36, Enamel); s.Lathe({3.6, 0, 8.60}, {{2.34, 0}, {2.42, 1.15}}, 36, Pane); for (int i = 0; i < 10; i++) { const double a = i * Pi / 5; s.Bar({3.6 + 2.40 * std::cos(a), 2.40 * std::sin(a), 8.6}, {3.6 + 2.48 * std::cos(a), 2.48 * std::sin(a), 9.75}, .07, .07, 8, Gold); }
	s.Lathe({3.6, 0, 9.72}, {{2.5, 0}, {2.62, .10}, {2.5, .24}, {1.6, .62}, {.5, .86}, {.2, .92}, {.18, 1.05}}, 40, Enamel); s.Blob({3.6, 0, 10.95}, {.36, .36, .30}, 18, Gold);
	/* A biscuit leans in the front cup, and a striped straw in the last one carries its smoke. */
	{ const Placed cookie(s, s.at.Moved({15.6, .6, 7.9}).Tipped(1.25)); s.Lathe({0, 0, -.14}, {{1.75, 0}, {1.9, .1}, {1.75, .28}, {0, .32}}, 30, Made(Surface::Plain, 0xD99A4E, .75)); for (int i = 0; i < 9; i++) { const double a = i * 2.4, q = .45 * std::sqrt(double(i)); s.Blob({q * std::cos(a), q * std::sin(a), .16}, {.17, .17, .09}, 10, Made(Surface::Plain, 0x5A3420, .5)); } }
	const Stack &f = p.funnels[0]; s.Bar(f.at, f.at + V3{-f.lean * f.high, 0, f.high}, f.r, f.r, 24, Milk); for (int i = 0; i < 5; i++) { const auto at = [&](double t) { return f.at + V3{-f.lean * f.high * t, 0, f.high * t}; }; s.Bar(at(.08 + i * .19), at(.17 + i * .19), f.r * 1.03, f.r * 1.03, 24, ToyPaint(0)); }
	/* Tables on the deck behind and before the cups. */
	Random r(9581);
	for (double x : {-14.8, -17.2, -19.6, 20.4}) SeatedRow(s, {x, 0, 2.75}, x > 0 ? 2.0 : 2.9, x > 0 ? 1 : -1, r, .75);
	Mast(s, {9.2, 0, 2.75}, p.lamp.z - 2.75, .13, Gold); Pennants(s, {9.2, 0, 12.6}, {25.5, 0, 4.0}, 14); Pennants(s, {9.2, 0, 12.6}, {-23.5, 0, 4.2}, 22);
	for (double e : {1.0, -1.0}) { LifeRing(s, {-1.8, e * 4.72, 3.35}, e * Pi / 2, .4); LifeRing(s, {9.2, e * 4.72, 3.35}, e * Pi / 2, .4); Bitts(s, {22.5, e * 1.6, 2.95}, 0, .9); Bitts(s, {-22.5, e * 1.6, 2.95}, 0, .9); }
	ShipFlag(s, {-26.6, 0, 3.4}, 2.8, 2.3);
}

void Bathtub(Shape &s)
{
	const ShipPlan &p = PlanOf(Boat::Bathtub);
	const Keel k{.length = 53.4, .beam = 5.5, .draught = 1.2, .edge = 1.7, .bow = .35, .stern = .35, .rake = .5, .over = 1.0, .fore = 5.5, .aft = 5.5, .closed = 1, .wall = .45, .full = 1};
	k.Skin(s, {.below = Enamel, .line = Gold, .body = Enamel, .top = Milk, .deck = Milk, .boot = .3, .line_high = .10, .top_high = .5});
	/* The thick white rim, all around. */
	for (double e : {1.0, -1.0}) { std::vector<V3> rim; for (int i = 0; i <= 60; i++) { const double x = 26.45 * std::sin(Pi * (i / 60.0 - .5)); rim.push_back(k.On(x, k.Edge(x), e) + V3{0, 0, .03}); } s.Tube(rim, .15, .15, 12, Milk); }
	const Hold &h = p.holds[0]; Hatch(s, h.x0, h.x1, h.half, h.z, .6, Milk);
	/* Taps at the bow. */
	const Paint chrome = Made(Surface::Metal, 0xE2E5E6, .14);
	for (double e : {1.0, -1.0}) { s.Bar({23.6, e * .95, 1.3}, {23.6, e * .95, 2.2}, .20, .17, 16, chrome); for (int i = 0; i < 4; i++) { const double a = i * Pi / 2 + .4; s.Bar({23.6 + .06 * std::cos(a), e * .95 + .06 * std::sin(a), 2.3}, {23.6 + .5 * std::cos(a), e * .95 + .5 * std::sin(a), 2.3}, .09, .11, 10, chrome); } s.Blob({23.6, e * .95, 2.36}, {.17, .17, .12}, 14, e > 0 ? ToyPaint(0) : ToyPaint(3)); }
	{ const V3 tap[] = {{23.7, 0, 1.3}, {23.7, 0, 2.6}, {23.4, 0, 3.15}, {22.8, 0, 3.25}, {22.35, 0, 2.95}, {22.3, 0, 2.55}}; s.Tube(tap, .20, .18, 16, chrome); }
	/* The bath room at the back, with a shower over it. */
	DeckHouse(s, {.x0 = -23.4, .x1 = -15.2, .half = 1.75, .z = 1.25, .high = 1.75, .round = .4, .window = 1.5, .wide = .8, .tall = .7, .sill = .75, .holes = true, .front = false, .body = Milk, .roof = Enamel, .frame = Gold, .lip = .15});
	Bridge(s, -18.6, -15.6, 1.35, 3.1, 1.75, 0, Milk);
	{ const V3 pipe[] = {{-21.2, 0, 3.1}, {-21.2, 0, 5.3}, {-20.9, 0, 5.75}, {-20.3, 0, 5.85}, {-19.9, 0, 5.75}}; s.Tube(pipe, .09, .09, 12, chrome); s.Lathe({-19.9, 0, 5.52}, {{.42, 0}, {.42, .06}, {.14, .20}, {0, .22}}, 24, chrome); }
	Funnel(s, p.funnels[0].at, p.funnels[0].r, p.funnels[0].high, p.funnels[0].lean, 1);
	/* A cork on a chain, towels, foam at the bow and a duck that comes along. */
	{ std::vector<V3> chain; for (int i = 0; i <= 10; i++) chain.push_back({24.2 + .08 * i, .5 + .15 * i, 1.55 - .3 * std::sin(i * .31)}); s.Tube(chain, .035, .035, 6, Gold); s.Lathe({25.0, 1.4, 1.3}, {{.26, 0}, {.32, .22}, {0, .24}}, 16, Ink); }
	Random r(9582);
	for (int i = 0; i < 60; i++) { const double x = r.In(20.6, 25.2), y = r.Around(1.9), q = r.In(.14, .42); s.Blob({x, y * (x > 23 ? .8 : 1), 1.32}, {q, q, q * .8}, 10, Made(Surface::Plain, 0xF4FAFF, .25)); }
	{ const Paint duck = Made(Surface::Plain, 0xF9CB3B, .35); s.Blob({21.6, -1.1, 1.75}, {.55, .38, .34}, 18, duck); s.Blob({21.95, -1.1, 2.25}, {.28, .26, .27}, 16, duck); s.Blob({22.22, -1.1, 2.22}, {.13, .13, .05}, 10, ToyPaint(5)); for (double e : {1.0, -1.0}) s.Blob({22.13, -1.1 + e * .14, 2.34}, {.04, .04, .05}, 8, Ink); }
	for (double e : {1.0, -1.0}) { LifeRing(s, {-19.5, e * 1.82, 2.0}, e * Pi / 2, .26); s.Box({-22.6, e > 0 ? 1.76 : -1.84, 1.75}, {-21.6, e > 0 ? 1.84 : -1.76, 2.75}, ToyPaint(1), .02); Bitts(s, {-24.8, e * 1.1, 1.35}, 0, .5); }
	{ const Painting on = OnKeel(k, .5); for (int i = 0; i < 12; i++) on.Spot(s, {-19.5 + i * 3.6, .82, 0}, .26, .26, i % 2 ? Milk : Gold, 0, 16); }
	ShipFlag(s, {-25.3, 0, 1.7}, 1.7, 1.3);
}

void ToyCrate(Shape &s)
{
	const ShipPlan &p = PlanOf(Boat::ToyCrate);
	const Keel k{.length = 97.6, .beam = 17.4, .draught = 5.7, .edge = 5.4, .bow = 1.6, .stern = .7, .rake = 2.0, .over = 2.4, .fore = 20, .aft = 13, .closed = 1, .wall = 1.0, .full = .75};
	k.Skin(s, {.below = ToyPaint(0, .6), .line = Milk, .body = Wooden, .top = Enamel, .deck = Wooden.Times(.9), .boot = .6, .line_high = .3, .top_high = .9});
	const Painting on = OnKeel(k, 1.6);
	for (double z : {1.75, 2.85, 3.95}) { std::vector<V3> seam; for (double x = -44; x <= 42; x += 4.3) seam.push_back({x, z, .05}); on.Line(s, seam, Wooden.Times(.6)); }
	for (int i = 0; i < 6; i++) { const double x = -31 + i * 12.4; on.Spot(s, {x, 2.85, 0}, 1.55, 1.55, i % 2 ? ToyPaint(1) : ToyPaint(i ? 3 : 6), 0, 28); Painting over = on; over.lift = .07; for (double e : {1.0, -1.0}) { const V3 c = k.On(x, 2.85, e, .10); Star(s, c, 1.05, e, Milk); } }
	k.Raise(s, 37.5, 49, 2.0, Enamel, Wooden, Milk); k.Raise(s, -49, -24.5, 1.6, Enamel, Wooden, Milk);
	DeckRails(s, k, 37.8, 47.2, 2.0, 1.0, Milk); DeckRails(s, k, -47.4, -24.8, 1.6, 1.0, Milk);
	for (const Hold &h : p.holds) Hatch(s, h.x0, h.x1, h.half, h.z, 1.1, ToyPaint(h.x0 > 20 ? 0 : h.x0 > 5 ? 1 : h.x0 > -10 ? 2 : 3));
	for (const V3 &c : p.cranes) { s.Lathe({c.x, c.y, 4.4}, {{1.25, 0}, {1.25, .4}, {.9, .6}, {.85, c.z - 4.9}, {1.05, c.z - 4.6}, {1.05, c.z - 4.4}, {0, c.z - 4.4}}, 24, Milk); s.Lathe({c.x, c.y, 6.2}, {{.90, 0}, {.94, .1}, {.94, .9}, {.90, 1.0}}, 24, ToyPaint(0)); }
	/* The house: large blocks on top of each other, with round windows. */
	struct Cube { V3 low, high; int paint; };
	const Cube cubes[] = {{{-43.4, -6.6, 6.5}, {-35.2, 6.6, 10.3}, 3}, {{-34.9, -6.6, 6.5}, {-26.7, 6.6, 10.3}, 1}, {{-40.4, -5.2, 10.3}, {-28.6, 5.2, 14.0}, 0}};
	for (const Cube &c : cubes) {
		Block(s, c.low, c.high, c.paint, 0);
		for (double e : {1.0, -1.0}) for (double x = c.low.x + 1.5; x < c.high.x - 1; x += 1.75) Disc(s, {x, e > 0 ? c.high.y : c.low.y, (c.low.z + c.high.z) / 2}, {0, e, 0}, .55, Milk, Pane);
	}
	for (double y = -5; y < 5.1; y += 2) { Disc(s, {-26.7, y, 8.4}, {1, 0, 0}, .55, Milk, Pane); Disc(s, {-43.4, y, 8.4}, {-1, 0, 0}, .55, Milk, Pane); }
	Bridge(s, -34.2, -28.9, 4.2, 14.0, 2.6, 3.6, Milk);
	{ std::vector<V3> half; for (int i = 0; i <= 18; i++) { const double a = Pi * i / 18; half.push_back({0, 4.1 * std::cos(a), 16.85 + 2.0 * std::sin(a)}); } s.Plate(half, -34.0, -29.2, ToyPaint(6)); }
	const Stack &f = p.funnels[0]; for (int i = 0; i < 4; i++) s.Lathe({f.at.x - f.lean * f.high * i / 4, 0, f.at.z + i * f.high / 4}, {{f.r, 0}, {f.r, f.high / 4 - .15}, {f.r * .92, f.high / 4}, {0, f.high / 4}}, 30, i % 2 ? Milk : Enamel);
	{ const V3 r = p.radars[0]; s.Bar({r.x, r.y, 18.6}, r, .16, .12, 12, Milk); }
	Mast(s, {-37.5, 0, 14}, p.lamp.z - 14, .25, Milk); Mast(s, {44.0, 0, 7.9}, 8, .2, Milk); Pennants(s, {44.0, 0, 15.6}, {-31.0, 0, 18.7}, 60);
	/* Rope handles of the crate at both ends. */
	for (double e : {1.0, -1.0}) { LifeBoat(s, {-39.2, e * 7.4, 11.2}, 6.0, false, e); LifeRing(s, {-31, e * 6.72, 7.6}, e * Pi / 2, .45); Bitts(s, {40.5, e * 4.5, 7.85}, 0, 1.3); Bitts(s, {-45.8, e * 3.6, 7.35}, 0, 1.3); }
	Winch(s, {41.5, 0, 7.95}, 0, 1.5); Anchor(s, k, 41.0, 5.0, 1.6);
	ShipFlag(s, {-47.4, 0, 7.6}, 4.0, 3.8);
}

void Bottle(Shape &s)
{
	const ShipPlan &p = PlanOf(Boat::Bottle);
	const Keel k{.length = 53.6, .beam = 10.6, .draught = 2.9, .edge = 2.9, .bow = .9, .stern = .5, .rake = .9, .over = 2.0, .fore = 13, .aft = 10, .closed = 1, .wall = .3, .full = .5};
	k.Skin(s, {.below = ToyPaint(5, .6), .line = Milk, .body = Enamel, .top = Milk, .deck = Wooden, .boot = .4, .line_high = .2, .top_high = .3});
	DeckRails(s, k, -25.5, 25.5, 0, .9, Milk);
	/* A bottle lies in a cradle, with a cork in it. */
	const Paint green = Made(Surface::Metal, 0x3FA57C, .10), cork = Made(Surface::Wood, 0xC99762, .9);
	{
		const Placed lying(s, AlongX(s.at.Moved({-11.4, 0, 6.45})));
		s.Lathe({0, 0, 0}, {{0, .5}, {2.0, .35}, {3.1, .0}, {3.45, .35}, {3.5, 1.0}, {3.5, 5.0}}, 56, green);
		s.Lathe({0, 0, 0}, {{3.55, 5.0}, {3.55, 15.2}}, 56, Milk);
		s.Lathe({0, 0, 0}, {{3.58, 5.5}, {3.58, 5.9}}, 56, Enamel); s.Lathe({0, 0, 0}, {{3.58, 14.3}, {3.58, 14.7}}, 56, Enamel);
		s.Lathe({0, 0, 0}, {{3.5, 15.2}, {3.5, 18.6}, {3.3, 20.0}, {2.6, 21.6}, {1.75, 23.0}, {1.35, 24.4}, {1.25, 27.4}}, 56, green);
		s.Lathe({0, 0, 0}, {{1.25, 27.4}, {1.52, 27.5}, {1.55, 28.0}, {1.52, 28.5}, {1.2, 28.6}}, 40, green);
		s.Lathe({0, 0, 0}, {{1.08, 28.4}, {1.12, 30.4}, {1.02, 30.6}, {0, 30.6}}, 32, cork);
	}
	for (double x : {-8.0, 1.0, 5.6}) { std::vector<V3> cradle; for (int i = 0; i <= 14; i++) { const double a = Pi * (1.08 + .84 * i / 14); cradle.push_back({x, 3.75 * std::cos(a), 6.45 + 3.75 * std::sin(a)}); } for (size_t i = 0; i + 1 < cradle.size(); i++) s.Beam(cradle[i], cradle[i + 1], {1, 0, 0}, .7, .35, Wooden.Times(.8), .05); for (double e : {1.0, -1.0}) s.Bar({x, e * 3.4, 2.6}, {x, e * 3.5, 5.6}, .16, .16, 10, Wooden.Times(.8)); }
	/* The label: a wave with a star on it. */
	for (double e : {1.0, -1.0}) { const V3 c{-1.3, e * 3.62, 6.7}; Star(s, c, 1.35, e, Enamel); for (int i = 0; i < 7; i++) s.Blob({-5.1 + i * 1.25, e * 3.40, 5.25}, {.42, .14, .13}, 12, i % 2 ? ToyPaint(3) : ToyPaint(2)); }
	/* Lids on top, with a walk from the house. */
	for (double x : {-7.0, -1.2, 5.0}) { s.Lathe({x, 0, 9.8}, {{.62, 0}, {.62, .35}, {.45, .45}, {0, .46}}, 24, Gold); }
	s.Box({-13.0, -.45, 10.28}, {6.2, .45, 10.36}, Wooden, .02); for (double e : {1.0, -1.0}) { const V3 rail[] = {{-13.0, e * .45, 10.36}, {6.2, e * .45, 10.36}}; Railing(s, rail, .9, Milk); }
	DeckHouse(s, {.x0 = -22.6, .x1 = -13.2, .half = 3.7, .z = 2.75, .high = 2.7, .round = .6, .window = 1.8, .wide = 1.0, .tall = 1.0, .sill = .95, .holes = true, .front = false, .body = Milk, .roof = Wooden, .frame = Gold});
	DeckHouse(s, {.x0 = -21.4, .x1 = -13.6, .half = 3.0, .z = 5.57, .high = 2.5, .round = .6, .window = 1.7, .wide = .9, .tall = .9, .sill = .9, .front = false, .doors = false, .body = Enamel, .roof = Wooden, .frame = Milk});
	Bridge(s, -17.4, -13.6, 2.6, 8.2, 2.3, 1.6, Milk);
	/* The funnel is a corkscrew's friend: a cork with a gold ring. */
	const Stack &f = p.funnels[0]; s.Lathe(f.at, {{f.r, 0}, {f.r * 1.12, f.high * .92}, {f.r, f.high}, {0, f.high}}, 28, cork); s.Lathe(f.at, {{f.r * 1.08, f.high * .55}, {f.r * 1.16, f.high * .60}, {f.r * 1.16, f.high * .75}, {f.r * 1.12, f.high * .80}}, 28, Enamel);
	Mast(s, {-15.2, 0, 10.6}, p.lamp.z - 10.6, .14, Gold); Mast(s, {22.3, 0, 3.2}, 5.4, .13, Gold);
	for (double e : {1.0, -1.0}) { LifeRing(s, {-17.5, e * 3.8, 4.0}, e * Pi / 2, .38); LifeBoat(s, {-20.0, e * 3.9, 6.8}, 4.6, false, e); Bitts(s, {23.4, e * 1.6, 3.5}, 0, .9); Bitts(s, {-24.2, e * 2.0, 3.0}, 0, .9); }
	Winch(s, {20.9, -1.8, 3.1}, 0, .9); Anchor(s, k, 22.6, 2.2, 1.0); ShipFlag(s, {-25.6, 0, 3.2}, 2.8, 2.4);
}

/* ---- In the air: z = 0 is the ground below its wheels. ---- */

void PaperDart(Shape &s)
{
	auto both = [&](V3 a, V3 b, V3 c, const Paint &p) { const V3 n = Norm(Cross(b - a, c - a)) * .012; s.Tri(a + n, b + n, c + n, p); s.Tri(a - n, c - n, b - n, p); };
	const Paint line = Made(Surface::Plain, 0x9FC4DE, .8);
	const V3 nose{5.9, 0, 1.95}, back{-5.7, 0, 1.05}, low{2.2, 0, 1.02};
	for (double k : {1.0, -1.0}) {
		const V3 rear{-5.7, k * .82, 2.35}, tip{-5.8, k * 5.0, 2.75}, end{-3.9, k * 5.0, 2.75}, fold{2.6, k * .62, 2.22};
		/* Body: a fold that is open above. */
		both(nose, fold, low, Sheet1); both(low, fold, rear, Sheet1); both(low, rear, back, Sheet1.Times(.94));
		/* Wing in two parts with a crease, its front edge in the colour of the company, and an ear at its end. */
		const V3 crease = Mix(rear, tip, .45), front = Mix(nose, end, .55);
		both(nose, front, fold, Sheet1); both(fold, front, crease, Sheet1); both(fold, crease, rear, Sheet1.Times(.97)); both(front, end, crease, Sheet1); both(end, tip, crease, Sheet1);
		const V3 up{0, 0, .02}; const V3 e0 = Mix(nose, end, .08), in0 = e0 + V3{-.5, -k * .02, 0}, in1 = end + V3{-.85, -k * .10, 0};
		both(e0 + up, end + up, in1 + up, Tinted); both(e0 + up, in1 + up, in0 + up, Tinted);
		both(end, tip, {-6.0, k * 5.3, 3.85}, Tinted); both(end, {-6.0, k * 5.3, 3.85}, {-4.9, k * 5.22, 3.6}, Tinted);
		/* Lines of a school book. */
		for (int i = 1; i < 9; i++) { const double t = i / 9.0; const V3 a = Mix(fold, rear, t), far = Mix(front, tip, std::min(1.0, t + .12)); s.Bar(a + up, Mix(a, far, t < .85 ? .96 : .8) + up, .010, .010, 4, line); }
		/* Round windows that somebody drew with a pencil. */
		const V3 n = Norm(Cross(rear - low, fold - low)) * (k > 0 ? 1.0 : -1.0), along = Norm(rear - fold);
		const V3 way = n.y * k > 0 ? n : n * -1.0, high = Norm(Cross(along, way)) * 1.0;
		for (int i = 0; i < 6; i++) {
			const V3 m = Mix(Mix(fold, rear, .06 + i * .15), Mix(low, back, .06 + i * .15), .36) + way * .03;
			for (int j = 0; j < 18; j++) { auto at = [&](int q, double r) { const double a = q * Pi / 9; return m + along * (r * std::cos(a)) + high * (r * std::sin(a)); }; Facing(s, at(j, .21), at(j, .26), at(j + 1, .26), at(j + 1, .21), way, way, way, way, Ink); Facing(s, at(j, 0), at(j, .21), at(j + 1, .21), at(j + 1, 0), way, way, way, way, Pane); }
		}
	}
	/* Floor inside, so that nobody looks through the fold. */
	both(nose, {2.6, .62, 2.20}, {2.6, -.62, 2.20}, Sheet1.Times(.95));
	both({2.6, .62, 2.20}, {2.6, -.62, 2.20}, {-5.6, -.80, 2.32}, Sheet1.Times(.9)); both({2.6, .62, 2.20}, {-5.6, -.80, 2.32}, {-5.6, .80, 2.32}, Sheet1.Times(.9));
	/* The pilot sits under a cup of glass. */
	s.Lathe({1.2, 0, 2.20}, {{.62, 0}, {.66, .04}, {.62, .09}}, 28, Gold);
	Person(s, {1.1, 0, 2.02}, ToyPaint(0), ToyPaint(3), true);
	for (double a : {0.0, Pi / 2}) { std::vector<V3> hoop; for (int i = 0; i <= 14; i++) { const double t = Pi * i / 14; hoop.push_back(V3{1.2 + .60 * std::cos(t) * std::cos(a), .60 * std::cos(t) * std::sin(a), 2.24 + .92 * std::sin(t)}); } s.Tube(hoop, .025, .025, 6, Gold); }
	/* Paper clip as its keel, and buttons as its wheels. */
	std::vector<V3> clip{{3.6, 0, 1.40}, {3.2, 0, 1.10}, {2.7, 0, 1.00}}; for (int i = 0; i <= 8; i++) { const double a = Pi * i / 8; clip.push_back({-4.4 - .14 * std::sin(a), 0, 1.12 - .14 * std::cos(a)}); } clip.push_back({1.6, 0, 1.28}); s.Tube(clip, .035, .035, 8, Made(Surface::Metal, 0xC9CED2, .25));
	for (const V3 &w : {V3{3.3, 0, .30}, V3{-1.9, 1.05, .34}, V3{-1.9, -1.05, .34}}) {
		s.Bar({w.x + (w.y == 0 ? 0 : .2), w.y * .25, 1.35}, w + V3{0, w.y == 0 ? .12 : 0, 0}, .04, .04, 8, Made(Surface::Metal, 0xC9CED2, .25));
		Frame f; f.o = w; f.y = {0, 0, -1}; f.z = {0, 1, 0};
		const double r = w.z; { const Placed tyre(s, AlongY(s.at.Moved(w))); s.Lathe({0, 0, -.08}, {{r * .7, 0}, {r * .94, 0}, {r, .04}, {r, .12}, {r * .94, .16}, {r * .7, .16}, {r * .7, 0}}, 22, Rubber); }
		ToyButton(s, f, r * .74, ToyPaint(w.y == 0 ? 1 : 0), 20);
	}
	/* Fin with a flag, in front of the pinwheel that pushes it. */
	both({-3.6, 0, 2.3}, {-5.5, 0, 2.3}, {-5.6, 0, 4.0}, Tinted);
	s.Bar({-5.55, 0, 2.05}, {-5.92, 0, 2.05}, .05, .05, 10, Gold);
}

/** Leg with a wheel of a button, below `top`. */
void ToyLeg(Shape &s, V3 top, V3 wheel, const Paint &p) { s.Bar(top, wheel, .045, .045, 8, Made(Surface::Metal, 0xC9CED2, .25)); ButtonWheel(s, wheel, wheel.z, p); }
/** Wing or fin of one slab, painted the same on both sides. */
void Slab(Shape &s, std::initializer_list<Slice> slices, V3 up, const Paint &p, const Paint &edge) { const std::vector<Slice> all(slices); Wing(s, all, up, p, p, edge, edge); }

void RubberPlane(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::RubberBand);
	const Paint tissue = Made(Surface::Plain, 0xFBF0D4, .7), band = Made(Surface::Plain, 0xB5523A, .6);
	Fuselage f; f.length = 17.6; f.wide = .84; f.tall = 1.02; f.z = 2.55; f.nose = 2.6; f.tail = 8; f.droop = .1; f.lift = .55; f.blunt = .42; f.end = .12; f.square = 4.5;
	f.Skin(s, {-.5, .15, .75}, [&](int part, double x) { return part == 0 ? Wooden : x > 6.6 ? Wooden : part == 1 ? Tinted : tissue; });
	f.Windows(s, -2.8, 4.6, 1.05, .36, .32, .28, Wooden); f.Door(s, -3.9, 2.0, .80, 1.30, Wooden, 1);
	for (double k : {1.0, -1.0}) f.Window(s, 6.2, .62, .42, .24, Wooden, static_cast<int>(k));
	/* The engine: a rubber band, wound up between two hooks. */
	for (int j = 0; j < 2; j++) { std::vector<V3> t; for (int i = 0; i <= 150; i++) { const double x = 7.6 - i * .083, a = i * .55 + j * Pi, q = .10 * std::min(1.0, std::min(i, 150 - i) / 8.0); t.push_back({x, q * std::cos(a), 1.14 + q * std::sin(a)}); } s.Tube(t, .05, .05, 6, band); }
	{ const V3 front[] = {{8.2, 0, 2.3}, {8.0, 0, 1.4}, {7.6, 0, 1.14}}; s.Tube(front, .06, .06, 8, Gold); const V3 back[] = {{-5.2, 0, 2.4}, {-5.1, 0, 1.35}, {-4.85, 0, 1.14}}; s.Tube(back, .06, .06, 8, Gold); }
	s.Bar({8.5, 0, 2.45}, {9.12, 0, 2.45}, .10, .10, 14, Gold); s.Lathe({8.7, 0, 2.2}, {{0, 0}, {.0, .5}}, 6, Gold);
	/* Wing of thin wood with tissue over it, held by rubber bands. */
	BothWings(s, {{{3.5, .05, 3.78}, 3.0, .22}, {{3.4, 6.2, 3.95}, 2.8, .20}, {{2.9, 11.2, 4.75}, 2.0, .13}, {{2.4, 12.42, 5.0}, 1.0, .06}}, Tinted, tissue, Wooden, Wooden);
	for (int i = 0; i < 9; i++) for (double k : {1.0, -1.0}) { const double y = 1.2 + i * 1.12, t = y < 6.2 ? y / 6.2 : 1, q = y < 6.2 ? 0 : (y - 6.2) / 5.0; const double x0 = 3.5 - .1 * t - .5 * q, z = 3.78 + .17 * t + .80 * q, c = 3.0 - .2 * t - .8 * q; s.Beam({x0 - .25, k * y, z + .125}, {x0 - c + .1, k * y, z + .05}, {0, 1, 0}, .07, .05, Wooden, .01); }
	for (double x : {3.1, .9}) for (double k : {1.0, -1.0}) { s.Bar({x, k * .80, 2.9}, {x, k * .80, 3.98}, .05, .05, 8, band); s.Bar({x, k * .75, 3.96}, {x, 0, 4.02}, .05, .05, 8, band); s.Bar({x, k * .82, 2.4}, {x - .2, k * 4.6, 3.85}, .055, .055, 8, Wooden); }
	Slab(s, {{{-5.9, 0, 3.0}, 2.7, .12}, {{-6.9, 0, 4.7}, 1.9, .10}, {{-7.5, 0, 5.4}, .9, .05}}, {0, 1, 0}, Tinted, Wooden);
	BothWings(s, {{{-6.0, .05, 3.05}, 2.3, .13}, {{-6.6, 3.2, 3.1}, 1.5, .08}, {{-7.0, 3.7, 3.12}, .8, .04}}, tissue, tissue, Wooden, Wooden);
	for (double k : {1.0, -1.0}) { ToyLeg(s, {3.4, k * .5, 1.8}, {3.9, k * 1.3, .46}, ToyPaint(0)); s.Bar({2.2, k * .5, 1.8}, {3.9, k * 1.3, .46}, .04, .04, 8, Made(Surface::Metal, 0xC9CED2, .25)); }
	ToyLeg(s, {-7.6, 0, 2.6}, {-7.9, 0, .24}, ToyPaint(1));
	Lamp(s, p.tip, .06, 0xE04030); Lamp(s, {p.tip.x, -p.tip.y, p.tip.z}, .06, 0x40C060);
}

void PencilJet(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::PencilJet);
	constexpr double R = 1.95, Z = 3.95;
	const Paint lead = Made(Surface::Metal, 0x3A3B42, .4), ferrule = Made(Surface::Metal, 0xD8DCDE, .2), gum = Made(Surface::Plain, 0xF08FA8, .7), ruler = Made(Surface::Wood, 0xEFCB7E, .5);
	/* Six flat sides, one of them below. */
	auto at = [&](double x, int i, double r) { const double a = Pi / 3 * i; return V3{x, r * std::cos(a), Z + r * std::sin(a)}; };
	for (int i = 0; i < 6; i++) {
		const double m = Pi / 3 * (i + .5); const V3 n{0, std::cos(m), std::sin(m)};
		for (int q = 0; q < 14; q++) { const double x0 = -13.6 + q * 1.8, x1 = x0 + 1.8; Facing(s, at(x0, i, R), at(x1, i, R), at(x1, i + 1, R), at(x0, i + 1, R), n, n, n, n, i == 1 ? Milk : i == 4 ? Enamel.Times(.75) : Enamel); }
		/* Where it was sharpened, the paint ends in waves. */
		std::vector<V3> edge; for (int q = 0; q <= 8; q++) { const double t = q / 8.0; edge.push_back(Mix(at(0, i, R), at(0, i + 1, R), t) + V3{11.6 + 1.0 * std::pow(std::abs(2 * t - 1), 2), 0, 0}); }
		for (int q = 0; q < 8; q++) { const V3 a{11.6, edge[q].y, edge[q].z}, b{11.6, edge[q + 1].y, edge[q + 1].z}, o{0, n.y * .012, n.z * .012}; Facing(s, a + o, edge[q] + o, edge[q + 1] + o, b + o, n, n, n, n, i == 1 ? Milk : Enamel); }
	}
	s.Bar({11.5, 0, Z}, {17.0, 0, Z - .35}, R * .985, .52, 6, Wooden.Times(1.08)); s.Bar({16.9, 0, Z - .345}, {18.85, 0, Z - .47}, .56, .05, 24, lead);
	{
		const Placed along(s, AlongX(s.at.Moved({-17.0, 0, Z})));
		s.Lathe({0, 0, 0}, {{1.80, 0}, {1.90, .3}, {1.90, .8}, {1.99, .9}, {1.99, 1.2}, {1.90, 1.3}, {1.90, 2.1}, {1.99, 2.2}, {1.99, 2.5}, {1.90, 2.6}, {1.90, 3.45}, {1.7, 3.5}}, 36, ferrule);
		s.Lathe({0, 0, 0}, {{0, -1.95}, {.9, -1.85}, {1.5, -1.45}, {1.72, -.8}, {1.75, .1}}, 36, gum);
	}
	/* Windows and doors on the two upper sides. */
	for (double k : {1.0, -1.0}) {
		const V3 out{0, k * std::cos(Pi / 6), std::sin(Pi / 6)}; const V3 mid{0, k * R * .866 * std::cos(Pi / 6), Z + R * .866 * std::sin(Pi / 6)};
		for (int i = 0; i < 17; i++) { const double x = -10.8 + i * 1.12; Disc(s, V3{x, 0, 0} + mid, out, .27, Milk, Pane); }
		s.Beam(V3{9.2, 0, 0} + mid - V3{0, k * -.42, .72}, V3{9.2, 0, 0} + mid + V3{0, k * -.42, .72}, {1, 0, 0}, .95, .06, Milk, .02);
		for (int i = 0; i < 2; i++) Disc(s, {12.8 + i * 1.0, k * (.62 - i * .05), Z + 1.38 - i * .28}, {.33, k * .45, .85}, .30, Gold, Pane);
		/* Letters stamped in gold. */
		for (int i = 0; i < 8; i++) s.Box({3.0 - i * .52, k * .52 - .20, Z + R * .866}, {3.30 - i * .52, k * .52 + .20, Z + R * .866 + .012}, i % 3 == 1 ? Gold.Times(.8) : Gold, .003);
		/* Wings of rulers. */
		auto lead_edge = [&](double y) { return 4.2 - (y - 1.4) * .52; };
		Slab(s, {{{4.9, k * .3, 2.95}, 6.0, .42}, {{lead_edge(6), k * 6.0, 3.12}, 4.6, .32}, {{lead_edge(16.4), k * 16.4, 3.75}, 2.6, .18}, {{lead_edge(16.95), k * 16.95, 3.80}, 2.2, .10}}, {0, 0, 1}, ruler, Enamel);
		for (int i = 0; i < 40; i++) { const double y = 2.4 + i * .35, t = (y - 6) / 10.4, z = y < 6 ? 2.95 + (y - .3) / 5.7 * .17 : 3.12 + t * .63, thick = y < 6 ? .37 - (y - .3) / 5.7 * .05 : .32 - t * .14, x = lead_edge(std::max(y, 1.4)) - .25; s.Beam({x, k * y, z + thick * .42}, {x - (i % 5 ? .55 : 1.05), k * y, z + thick * .52}, {0, 1, 0}, .055, .05, Ink, .005); }
	}
	for (const Jet &j : p.jets) { JetEngine(s, j, ToyPaint(j.at.y > 0 ? 0 : 0), ferrule); Pylon(s, j, 3.15, 2.0, Milk); }
	/* The fin is a set square with a round hole. */
	Slab(s, {{{-9.2, 0, Z + 1.4}, 6.6, .30}, {{-15.4, 0, 11.6}, 1.9, .16}}, {0, 1, 0}, Enamel, Milk); for (double k : {1.0, -1.0}) Disc(s, {-13.7, k * .135, 7.4}, {0, k, 0}, .85, Milk, Pane);
	BothWings(s, {{{-12.6, .4, Z + .6}, 3.6, .26}, {{-15.0, 6.0, Z + .9}, 1.8, .13}, {{-15.4, 6.4, Z + .92}, 1.2, .07}}, ruler, ruler, Enamel, Enamel);
	Lamp(s, p.tip, .09, 0xE04030); Lamp(s, {p.tip.x, -p.tip.y, p.tip.z}, .09, 0x40C060);
}

void PiggyBank(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::PiggyBank);
	const Paint pig = Made(Surface::Plain, 0xF6A9B8, .25), dark = Made(Surface::Plain, 0xE27F94, .3);
	const Round body{{{-14.0, 5.6, .30, .30, .30}, {-13.5, 5.35, 1.1, .95, 1.0}, {-11.8, 4.95, 2.05, 1.75, 2.1}, {-8.5, 4.55, 2.75, 2.35, 2.75}, {-3.5, 4.45, 3.0, 2.65, 2.85}, {2.5, 4.45, 3.0, 2.65, 2.85}, {7.0, 4.45, 2.75, 2.5, 2.65}, {10.4, 4.45, 2.25, 2.1, 2.15}, {12.8, 4.40, 1.65, 1.45, 1.45}, {14.0, 4.35, 1.10, .95, .95}}};
	body.Skin(s, 48, [&](V3) { return pig; });
	Painting on = body.Paints(.3);
	/* A belt in the colour of the company, with coins on it. */
	{ std::vector<V3> band; for (double x = -11.0; x <= 8.0; x += .5) band.push_back({x, 3.55, .42}); on.Line(s, band, Enamel); }
	for (int i = 0; i < 6; i++) { const double x = -9.6 + i * 3.2; Painting over = on; over.lift = .05; over.Spot(s, {x, 3.55, 0}, .72, .72, Gold, 0, 26); over.lift = .08; over.Spot(s, {x, 3.55, 0}, .52, .52, Gold.Times(1.2), 0, 22); over.lift = .10; over.Spot(s, {x, 3.55, 0}, .16, .34, Gold.Times(.75), 0, 12); }
	for (double x : {-6.4, -3.2, 0.0, 3.2, 6.4}) Porthole(s, on, x, 5.25, .34, Gold);
	/* Snout, eyes and ears. The windscreen is above the snout. */
	s.Bar({13.5, 0, 4.30}, {15.55, 0, 4.30}, 1.02, 1.12, 30, dark); s.Blob({15.55, 0, 4.30}, {.22, 1.12, 1.12}, 30, pig.Times(1.05)); for (double k : {1.0, -1.0}) s.Blob({15.74, k * .42, 4.35}, {.08, .20, .34}, 16, dark.Times(.5));
	{ const V3 smile[] = {{13.65, 1.05, 3.65}, {14.0, .85, 3.22}, {14.25, 0, 3.02}, {14.0, -.85, 3.22}, {13.65, -1.05, 3.65}}; s.Tube(smile, .07, .07, 8, dark.Times(.6)); }
	for (double k : {1.0, -1.0}) {
		Disc(s, {12.55, k * .60, 5.72}, {.62, k * .28, .72}, .46, Gold, Pane); Disc(s, {11.55, k * 1.42, 5.72}, {.30, k * .72, .62}, .40, Gold, Pane);
		s.Blob({12.55, k * 1.62, 4.95}, {.22, .16, .28}, 16, Ink); s.Blob({12.70, k * 1.72, 5.07}, {.06, .06, .07}, 8, Bright);
		const Paint ear = dark; for (int i = 0; i < 2; i++) { const V3 a{9.9, k * .95, 6.35}, b{9.1, k * 1.95, 5.95}, c{10.75, k * 2.05, 7.65}, n = Norm(Cross(b - a, c - a)) * (i ? -.06 : .06); if (i) s.Tri(a + n, c + n, b + n, ear); else s.Tri(a + n, b + n, c + n, pig); } for (const V3 &root : {V3{9.9, k * .95, 6.35}, V3{9.1, k * 1.95, 5.95}}) s.Bar(root, {10.75, k * 2.05, 7.65}, .11, .11, 8, pig); s.Blob({10.75, k * 2.05, 7.65}, {.12, .12, .12}, 10, pig);
		s.Blob({12.2, k * 1.75, 4.05}, {.30, .18, .24}, 14, ToyPaint(0));
	}
	/* High wing, with the slot for coins behind it. */
	BothWings(s, {{{4.4, .05, 7.35}, 6.2, .85}, {{4.0, 6.0, 7.5}, 5.4, .65}, {{2.6, 18.8, 7.95}, 3.0, .28}, {{2.2, 19.6, 8.0}, 2.2, .14}, {{1.8, 19.92, 8.02}, 1.2, .07}}, Enamel, Milk, Gold, Milk);
	s.Blob({1.4, 0, 7.05}, {4.3, 1.5, .75}, 26, pig); s.Box({-5.6, -.20, 7.00}, {-2.6, .20, 7.13}, Gold, .03); s.Box({-5.4, -.09, 7.10}, {-2.8, .09, 7.15}, Ink, .01);
	{ const Placed coin(s, AlongY(s.at.Moved({-4.1, 0, 7.55}))); s.Lathe({0, 0, -.06}, {{0, 0}, {.72, 0}, {.76, .03}, {.76, .09}, {.72, .12}, {0, .12}}, 30, Gold); }
	for (const Screw &w : p.screws) Nacelle(s, w.at + V3{-.10, 0, 0}, .62, 4.2, Milk, false);
	/* Tail: a fin, and a curl below it. */
	Slab(s, {{{-9.0, 0, 6.3}, 4.6, .45}, {{-11.8, 0, 10.2}, 2.6, .24}, {{-12.6, 0, 10.8}, 1.4, .10}}, {0, 1, 0}, Enamel, Milk); Emblem(s, {-12.0, 0, 8.5}, .85, .22);
	BothWings(s, {{{-10.2, .05, 6.2}, 3.4, .34}, {{-11.6, 6.4, 6.5}, 2.0, .16}, {{-12.0, 6.9, 6.52}, 1.3, .08}}, Enamel, Milk, Milk, Milk);
	{ std::vector<V3> curl; for (int i = 0; i <= 40; i++) { const double a = i * .33; curl.push_back({-13.85 - i * .048, .42 * std::sin(a) * std::min(1.0, i / 8.0), 5.6 + .42 * (1 - std::cos(a)) * std::min(1.0, i / 8.0)}); } s.Tube(curl, .16, .08, 10, dark); }
	/* Little feet, where the wheels come out. */
	for (const Leg &l : p.legs) s.Blob({l.x, l.y, 1.95}, {1.15, .62, .55}, 20, dark);
	/* The door to its belly, on the left. */
	Lamp(s, p.tip, .10, 0xE04030); Lamp(s, {p.tip.x, -p.tip.y, p.tip.z}, .10, 0x40C060);
}

void Whirligig(Shape &s)
{
	/* A spinning top with a cabin of glass. */
	const PlanePlan &p = PlanOf(Plane::Whirligig);
	const V3 c{1.0, 0, .62};
	s.Lathe(c, {{0, 0}, {.25, .04}, {.75, .25}, {1.12, .55}}, 40, ToyPaint(1)); s.Lathe(c, {{1.12, .55}, {1.32, .82}}, 40, Enamel); s.Lathe(c, {{1.32, .82}, {1.36, .92}, {1.32, 1.02}}, 40, Gold);
	s.Lathe(c, {{1.30, 1.02}, {1.18, 1.62}}, 40, Pane); for (int i = 0; i < 9; i++) { const double a = i * 2 * Pi / 9 + .35; s.Bar(c + V3{1.31 * std::cos(a), 1.31 * std::sin(a), 1.0}, c + V3{1.19 * std::cos(a), 1.19 * std::sin(a), 1.64}, .04, .04, 8, Milk); }
	s.Lathe(c, {{1.22, 1.60}, {1.24, 1.68}, {1.05, 1.86}}, 40, Gold); s.Lathe(c, {{1.05, 1.86}, {.72, 2.08}}, 40, Enamel); s.Lathe(c, {{.72, 2.08}, {.38, 2.26}, {.16, 2.36}}, 40, ToyPaint(0)); s.Lathe(c, {{.13, 2.32}, {.10, 2.95}, {.17, 2.98}, {0, 3.06}}, 18, Gold);
	for (int i = 0; i < 12; i++) { const double a = i * Pi / 6; s.Blob(c + V3{1.225 * std::cos(a), 1.225 * std::sin(a), .68}, {.09, .09, .09}, 10, Milk); }
	/* A pencil is its tail. */
	{ const Placed back(s, s.at.Moved({.2, 0, 2.02}).Tipped(.07).Turned(Pi)); CrayonAt(s, {0, 0, 0}, 5.55, .17, ToyPaint(6), false); }
	Slab(s, {{{-4.3, 0, 2.45}, .95, .06}, {{-4.75, 0, 3.15}, .6, .05}}, {0, 1, 0}, Enamel, Milk); BothWings(s, {{{-3.5, .05, 2.3}, .6, .05}, {{-3.6, .95, 2.3}, .42, .04}}, Enamel, Enamel, Milk, Milk);
	s.Bar({-4.85, 0, 2.36}, {-4.85, -.30, 2.36}, .05, .04, 10, Gold);
	/* Its skids are sticks of ice lollies. */
	for (double k : {1.0, -1.0}) { s.Box({-.75, k * 1.12 - .13, .0}, {2.75, k * 1.12 + .13, .06}, Wooden, .02); s.Blob({2.75, k * 1.12, .03}, {.13, .13, .03}, 14, Wooden); s.Blob({-.75, k * 1.12, .03}, {.13, .13, .03}, 14, Wooden); for (double x : {.1, 1.9}) s.Bar({x, k * 1.12, .04}, {1.0 + (x - 1.0) * .7, k * .72, .98}, .045, .045, 8, Gold); }
	Lamp(s, {2.35, 0, 1.40}, .09, 0xFFF2D0); Lamp(s, p.tip, .05, 0xE04030); Lamp(s, {p.tip.x, -p.tip.y, p.tip.z}, .05, 0x40C060);
}

/* ---- Clothes for trains that are the same in all worlds. The numbers of the bodies are those of train_beam.cpp and train_glide.cpp. ---- */

using sleek::Smooth, sleek::Strip;

/** Large round eye that looks along `out`. */
void Eye(Shape &s, V3 at, V3 out, double r)
{
	const Paint white = Made(Surface::Plain, 0xFBF6EA, .4);
	out = Norm(out);
	s.Blob(at, {r, r, r}, 20, white); s.Blob(at + out * (.52 * r), {.58 * r, .58 * r, .58 * r}, 16, Ink); s.Blob(at + out * (.98 * r) + V3{0, 0, .22 * r}, {.15 * r, .15 * r, .15 * r}, 8, white);
}
/** Eyes on both sides of a nose. `a`: how far above its middle. */
void Eyes(Shape &s, const Fuselage &f, double x, double a, double r) { for (double k : {1.0, -1.0}) { V3 p = f.P(x, a); p.y *= k; Eye(s, p, {1, k * .55, .12}, r); } }
/** One long feather, leaf or petal, that lies along `way`. */
void Feather(Shape &s, V3 at, V3 way, double length, double wide, const Paint &p)
{
	Frame f; f.o = s.at.At(at); f.x = s.at.Way(Norm(way)); f.y = Norm(Cross({0, 0, 1}, f.x)); f.z = Cross(f.x, f.y);
	const Placed placed(s, f); s.Blob({length / 2, 0, 0}, {length / 2, wide / 2, .035}, 14, p);
}
/** Wings folded over the back of a roof. */
void Folded(Shape &s, double x, double z, const Paint &a, const Paint &b, const Paint &c)
{
	for (double k : {1.0, -1.0}) for (int row = 0; row < 3; row++) for (int i = 0; i < 4 - row; i++) Feather(s, {x - i * .62, k * (.34 + .17 * row + .06 * i), z + .05 + .05 * (2 - row)}, {-1, k * .10, -.004}, 3.1 - .75 * row, .52, row == 0 ? a : row == 1 ? b : c);
}
/** A star on a spring. */
void Spring(Shape &s, V3 foot, double high, double r, const Paint &p)
{
	std::vector<V3> coil; for (int i = 0; i <= 40; i++) { const double a = i * .9; coil.push_back(foot + V3{.07 * std::cos(a), .07 * std::sin(a), high * i / 40}); }
	s.Tube(coil, .016, .016, 5, Gold);
	const V3 top = foot + V3{0, 0, high + r * .8};
	for (double k : {1.0, -1.0}) Star(s, top + V3{0, k * .03, 0}, r, k, p);
	s.Blob(top, {r * .42, .06, r * .42}, 10, p);
}
/** Flower on a stem: 0 a bell that hangs, 1 a thistle. */
void Bloom(Shape &s, V3 foot, V3 top, int kind, double size)
{
	const Paint green = Made(Surface::Plain, 0x5E9A55, .5), petals = kind ? Made(Surface::Plain, 0xB06CC4, .5) : Made(Surface::Metal, 0x7F8FE8, .3);
	const V3 path[] = {foot, Mix(foot, top, .6) + V3{0, 0, .3 * (top.z - foot.z)}, top}; s.Tube(path, .04, .03, 7, green);
	if (kind) {
		s.Blob(top + V3{0, 0, .16 * size}, {.24 * size, .24 * size, .22 * size}, 14, green);
		for (int i = 0; i < 26; i++) { const double a = i * 2.4, q = std::sqrt(i / 26.0); const V3 way{q * .8 * std::cos(a), q * .8 * std::sin(a), 1}; s.Bar(top + V3{0, 0, .26 * size}, top + V3{0, 0, .26 * size} + Norm(way) * (.42 * size), .05 * size, .025 * size, 6, petals); }
	} else {
		s.Lathe(top - V3{0, 0, .55 * size}, {{.30 * size, 0}, {.24 * size, .07 * size}, {.20 * size, .30 * size}, {.13 * size, .46 * size}, {0, .55 * size}}, 18, petals);
		s.Blob(top - V3{0, 0, .56 * size}, {.07 * size, .07 * size, .07 * size}, 10, Gold);
	}
}
void Buttons(Shape &s)
{
	for (double k : {1.0, -1.0}) for (int i = 0; i < 3; i++) { Frame f; f.o = {(i - 1) * 2.1, k * 1.435, 1.08}; f.x = {k, 0, 0}; f.y = {0, 0, 1}; f.z = Cross(f.x, f.y) * 1.0; if (f.z.y * k < 0) { f.x = -f.x; f.z = -f.z; } ToyButton(s, f, .27, ToyPaint(k > 0 ? i : i + 3), 26); }
}
void BluebellDress(Shape &s)
{
	/* Bells along the edge of its roof, and a garland. */
	for (double k : {1.0, -1.0}) {
		std::vector<V3> vine; for (int i = 0; i <= 30; i++) vine.push_back({-2.7 + i * .18, k * 1.36, 3.50 + .06 * std::sin(i * 1.3)}); s.Tube(vine, .05, .05, 6, Made(Surface::Plain, 0x5E9A55, .5));
		for (int i = 0; i < 6; i++) Feather(s, {-2.5 + i * .95, k * 1.30, 3.56}, {.8, -k * .5, .35}, .45, .18, Made(Surface::Plain, 0x76B268, .5));
		for (double x : {-2.6, 2.6}) for (double y : {.45, 1.05}) Bloom(s, {x, k * y, 3.62}, {x * 1.18, k * y, 4.28 - y * .15}, 0, 1.0);
	}
}
void ThistleDress(Shape &s)
{
	for (double e : {1.0, -1.0}) { Bloom(s, {e * 7.7, 0, 3.6}, {e * 7.9, 0, 3.92}, 1, 1.05); for (double k : {1.0, -1.0}) { Bloom(s, {e * 7.4, k * .5, 3.6}, {e * 7.45, k * .72, 3.78}, 1, .8); for (int i = 0; i < 2; i++) Feather(s, {e * (7.0 - i * .5), k * .4, 3.70}, {-e, k * .5, .25}, .9, .26, Made(Surface::Plain, 0x5E9A55, .5)); } }
	for (double x : {-2.4, 0.0, 2.4}) Bloom(s, {x, 0, 3.6}, {x, 0, 3.76}, 1, .7);
}
void LarkspurDress(Shape &s)
{
	/* A lark between two long flowers. */
	const Paint green = Made(Surface::Plain, 0x5E9A55, .5), sand = Made(Surface::Plain, 0xD9A86A, .6), cream = Made(Surface::Plain, 0xFBEFD6, .6);
	for (double e : {1.0, -1.0}) for (double k : {1.0, -1.0}) { s.Bar({e * 1.3, k * .62, 3.84}, {e * 4.0, k * .62, 3.88}, .05, .03, 6, green); for (int i = 0; i < 12; i++) { const double q = .20 - i * .010; s.Blob({e * (1.6 + i * .21), k * (.62 + .10 * (i % 2 ? 1 : -1)), 3.98 - i * .005}, {q, q, q * .8}, 9, i % 3 ? Made(Surface::Plain, 0x6A74DB, .5) : Made(Surface::Plain, 0xA98BE8, .5)); } }
	s.Blob({0, 0, 4.12}, {.55, .30, .32}, 18, sand); s.Blob({.12, 0, 4.05}, {.46, .27, .28}, 16, cream); s.Blob({.52, 0, 4.42}, {.25, .22, .23}, 16, sand);
	s.Bar({.70, 0, 4.42}, {.98, 0, 4.40}, .07, .01, 8, ToyPaint(1)); Feather(s, {.42, 0, 4.62}, {-1, 0, .9}, .35, .14, sand); Feather(s, {-.42, 0, 4.18}, {-1, 0, .35}, .75, .26, sand);
	for (double k : {1.0, -1.0}) { Eye(s, {.66, k * .15, 4.48}, {.6, k, .1}, .065); Feather(s, {.25, k * .28, 4.24}, {-1, k * .1, .12}, .85, .36, sand.Times(.8)); s.Bar({.05, k * .12, 3.84}, {.05, k * .12, 3.86}, .03, .03, 6, Gold); }
}
void HeronDress(Shape &s)
{
	const Fuselage f = Smooth(18.6, .13, 3.84, 1.45, 4.6, .56, .50, 3.4);
	Strip(s, f, 8.05, 9.28, -Pi / 2 + .02, Pi / 2, .030, ToyPaint(1)); Strip(s, f, 8.05, 9.28, -.16, -.06, .036, Ink);
	Eyes(s, f, 7.75, .72, .36);
	for (double k : {0.0, 1.0, -1.0}) Feather(s, {5.4, k * .22, 3.72}, {-1, k * .16, .42 - .08 * std::abs(k)}, 2.1, .26, k == 0 ? Ink : Enamel);
	Folded(s, .6, 3.84, Milk, Enamel, Milk);
}
void BuffaloDress(Shape &s)
{
	const Paint wool = Made(Surface::Plain, 0x8A5A3C, .95);
	Random r(9301);
	for (int i = 0; i < 110; i++) { const double x = r.In(.9, 7.6), y = r.In(-1.12, 1.12), q = r.In(.20, .32); s.Blob({x, y, (x > 6.8 ? 3.45 : 3.72) - .24 * y * y + r.In(0, .12)}, {q, q, q * .85}, 8, wool.Times(r.In(.85, 1.2))); }
	for (double k : {1.0, -1.0}) Eye(s, {9.02, k * .92, 2.42}, {1, k * .25, .05}, .30);
	std::vector<V3> ring; for (int i = 0; i <= 24; i++) { const double a = i * 2 * Pi / 24; ring.push_back({9.56 + .04 * std::cos(a), .30 * std::sin(a), 1.02 + .30 * std::cos(a)}); } s.Tube(ring, .055, .055, 9, Gold);
}
void DamselflyDress(Shape &s)
{
	const Fuselage f = Smooth(19.8, .13, 3.78, 1.44, 2.6, .46, .35, 3.4);
	for (double k : {1.0, -1.0}) { V3 p = f.P(9.05, .85); p.y *= k; s.Blob(p, {.42, .40, .46}, 22, Made(Surface::Metal, 0x49B8A0, .15)); Eye(s, p + V3{.24, k * .10, .10}, {1, k * .5, .2}, .20); std::vector<V3> feel{{8.5, k * .25, 3.6}, {8.7, k * .42, 4.05}, {9.1, k * .55, 4.30}}; s.Tube(feel, .03, .02, 6, Ink); s.Blob(feel.back(), {.09, .09, .09}, 10, ToyPaint(0)); }
	const Paint wing = Made(Surface::Metal, 0xBFE9EE, .12), vein = Made(Surface::Metal, 0x5FA9BC, .3);
	s.Blob({2.2, 0, 3.98}, {.75, .30, .26}, 18, Enamel);
	for (double k : {1.0, -1.0}) for (int i = 0; i < 2; i++) { const V3 at{2.4 - i * .7, k * .18, 4.12 - i * .10}, way{-1, k * (.10 + .07 * i), .02 - .03 * i}; Feather(s, at, way, 5.2 - i * .6, .78, wing); s.Bar(at + V3{0, 0, .03}, at + Norm(way) * (4.9 - i * .6) + V3{0, 0, .04}, .035, .012, 6, vein); }
	for (int i = 0; i < 8; i++) s.Blob({1.2 - i * .72, 0, 3.86}, {.40, .17, .14}, 12, i % 2 ? Gold : Enamel);
}
void PeregrineDress(Shape &s)
{
	const Fuselage f = Smooth(19.8, .13, 3.80, 1.46, 7.4, .62, .82, 3.2);
	Strip(s, f, 8.75, 9.86, -Pi / 2 + .02, Pi / 2, .030, ToyPaint(2)); Strip(s, f, 9.35, 9.86, -Pi / 2 + .02, Pi / 2, .040, Ink);
	Eyes(s, f, 8.15, .80, .32);
	Folded(s, .9, 3.86, Enamel, Gold, Milk);
}
void MoonbeamDress(Shape &s)
{
	const Fuselage f = Smooth(19.6, .30, 3.78, 1.46, 6.6, .60, .72, 3.0);
	/* It sleeps while it floats. */
	for (double k : {1.0, -1.0}) { std::vector<V3> lid; for (int i = 0; i <= 10; i++) { V3 p = f.P(8.0 + i * .07, .62 - .16 * std::sin(i * Pi / 10)); p.y *= k; lid.push_back(p * 1.0 + V3{.01, k * .015, .015}); } s.Tube(lid, .035, .035, 7, Ink); }
	std::vector<V3> moon; for (int i = 0; i <= 20; i++) { const double a = Pi / 2 + .35 + i * (2 * Pi - .7 - Pi / 1.6) / 20; moon.push_back({-4.6 + .42 * std::cos(a), 0, 4.42 + .42 * std::sin(a)}); }
	for (size_t i = 0; i + 1 < moon.size(); i++) { const double r0 = .16 * std::sin(Pi * i / 20.0) + .015, r1 = .16 * std::sin(Pi * (i + 1) / 20.0) + .015; s.Bar(moon[i], moon[i + 1], r0, r1, 12, Gold); }
	for (double x : {-8.6, -6.7, -1.0, 1.0}) Spring(s, {x, x < -7 || x > 0 ? .5 : -.5, 3.74}, .32, .24, Gold);
	/* Its nightcap. */
	s.Lathe({3.3, 0, 3.66}, {{.50, 0}, {.56, .08}, {.50, .18}}, 24, Milk); { const V3 cap[] = {{3.3, 0, 3.80}, {3.1, 0, 4.15}, {2.6, 0, 4.32}, {2.05, 0, 4.12}}; s.Tube(cap, .46, .07, 18, Enamel); s.Blob({2.0, 0, 4.04}, {.15, .15, .15}, 12, Milk); }
}
void WhisperDress(Shape &s)
{
	const Fuselage f = Smooth(19.8, .30, 3.80, 1.46, 3.6, .50, .30, 2.7);
	const double a = f.AngleAt(0, 1.75);
	for (double k : {1.0, -1.0}) {
		V3 p = f.P(9.45, a); p.y *= k; const V3 out = Norm({1, k * .30, 0}); s.Blob(p + out * .07, {.17, .17, .17}, 16, Ink); s.Blob(p + out * .21 + V3{0, 0, .06}, {.05, .05, .05}, 8, Bright);
		for (int i = 0; i < 3; i++) Feather(s, {7.4 - i * .16, k * (.62 + i * .10), 3.42}, {-.75, k * .25, 1}, 1.0 - i * .2, .30, i % 2 ? Milk : Enamel);
	}
	Strip(s, f, 9.52, 9.86, -.35, .35, .035, ToyPaint(1));
	Folded(s, 5.0, 3.90, Enamel, Milk, Enamel); Folded(s, -.6, 3.90, Enamel, Milk, Enamel);
}
void GlacierDress(Shape &s)
{
	/* A snowman lends it his nose, and penguins ride on its roof. */
	s.Bar({8.75, 0, 1.90}, {9.80, 0, 1.80}, .17, .025, 14, ToyPaint(1));
	for (double k : {1.0, -1.0}) Eye(s, {8.62, k * .50, 2.12}, {1, k * .15, .1}, .24);
	for (int i = -3; i <= 3; i++) s.Blob({9.60 - std::abs(i) * .012, i * .19, 1.12 + .022 * i * i}, {.06, .07, .07}, 9, Ink);
	const double at[] = {4.4, 3.2, .1, -3.1, -6.1};
	for (int i = 0; i < 5; i++) {
		const double size = i == 1 ? .62 : 1.0; const Placed one(s, s.at.Moved({at[i], i % 2 ? .3 : -.2, 3.72}).Turned(i * .5 - .8));
		const auto blob = [&](V3 m, V3 r, const Paint &p) { s.Blob(m * size, r * size, 14, p); };
		blob({0, 0, .42}, {.25, .27, .42}, Ink); blob({.07, 0, .38}, {.22, .21, .35}, Bright); blob({.02, 0, .86}, {.19, .19, .18}, Ink); blob({.20, 0, .84}, {.11, .05, .04}, ToyPaint(1));
		for (double k : {1.0, -1.0}) { blob({.15, k * .09, .91}, {.045, .045, .045}, Bright); blob({.10, k * .13, .03}, {.14, .08, .04}, ToyPaint(1)); blob({0, k * .28, .46}, {.09, .05, .27}, Ink); }
		blob({.01, 0, .70}, {.215, .215, .06}, ToyPaint(i));
	}
}
void MeteorDress(Shape &s)
{
	const Fuselage f = Smooth(19.8, .30, 3.66, 1.46, 9.0, .66, .86, 2.8);
	/* A rainbow is its tail. */
	for (int i = 0; i < 5; i++) Strip(s, f, -9.55 + i * .5, .7, .62 + i * .12, .62 + (i + 1) * .12, .022, ToyPaint(i));
	Eyes(s, f, 7.7, .75, .30);
	for (int i = 0; i < 4; i++) Spring(s, {-1.6 + i * .75, i % 2 ? .42 : -.42, 3.62}, .20 + .10 * (i % 3), .22, i % 2 ? Milk : Gold);
	for (double x : {-8.9, -6.7}) for (double k : {1.0, -1.0}) Star(s, {x, k * .84, 4.0}, .34, k, Gold);
}

} // namespace

void MakeToyDress(Shape &s, int index)
{
	constexpr void (*ALL[])(Shape &) = {Buttons, BluebellDress, ThistleDress, LarkspurDress, HeronDress, BuffaloDress, DamselflyDress, PeregrineDress, MoonbeamDress, WhisperDress, GlacierDress, MeteorDress};
	ALL[index - piece::TOY_BUTTONS](s);
}

void MakeToyVehicle(Shape &s, int index)
{
	switch (index) {
		case piece::TOY_AXLE: Axle(s); break;
		case piece::TOY_BOGIE: Bogie(s); break;
		case piece::TOY_WHEEL: Wheel(s); break;
		case piece::TOY_KEY: Key(s); break;
		case piece::TEAPOT: Teapot(s); break;
		case piece::TICK_TOCK: TickTock(s); break;
		case piece::NUTCRACKER: Nutcracker(s); break;
		case piece::ZIPPER: Zipper(s); break;
		case piece::BISCUIT_COACH: BiscuitCoach(s); break;
		case piece::BUTTON_TUB: ButtonTub(s, 5.2, 2.9); break;
		case piece::TOY_CHEST: Chest(s, 5.5, 3.2, false); break;
		case piece::PEG_TRAY: Tray(s, 6.0, 3.8, 1.34, 1.31); break;
		case piece::PAINT_POTS: PaintPots(s); break;
		case piece::CREAM_COACH: CreamCoach(s); break;
		case piece::BIG_BUTTON_TUB: ButtonTub(s, 7.5, 5.0); break;
		case piece::TREASURE_CHEST: Chest(s, 8.0, 5.3, true); break;
		case piece::LONG_TRAY: Tray(s, 9.0, 6.0, 1.30, 1.33); break;
		case piece::PAINT_BARRELS: PaintBarrels(s); break;
		case piece::BOOT_BUS: Boot(s); break;
		case piece::DUCK_BUS: Quack(s); break;
		case piece::SKATE_BUS: RollerSkate(s); break;
		case piece::ENVELOPE_VAN: Envelope(s); break;
		case piece::PARCEL_VAN: Parcel(s); break;
		case piece::BLOCK_TRUCK: BlockTruck(s); break;
		case piece::CRAYON_TRUCK: CrayonTruck(s); break;
		case piece::CRAYON_TRAILER: CrayonTrailer(s); break;
		case piece::CENTIPEDE: Centipede(s); break;
		case piece::REEL_TRAM: CottonReel(s); break;
		case piece::DRUM_TRUCK: DrumTruck(s); break;
		case piece::DOMINO_TRUCK: DominoTruck(s); break;
		case piece::PAPER_BOAT: PaperBoat(s); break;
		case piece::TEACUP_FERRY: Teacup(s); break;
		case piece::BATHTUB: Bathtub(s); break;
		case piece::TOY_CRATE: ToyCrate(s); break;
		case piece::BOTTLE_TANKER: Bottle(s); break;
		case piece::PAPER_DART: PaperDart(s); break;
		case piece::RUBBER_PLANE: RubberPlane(s); break;
		case piece::PENCIL_JET: PencilJet(s); break;
		case piece::PIGGY_BANK: PiggyBank(s); break;
		default: Whirligig(s); break;
	}
}

} // namespace rv::art
