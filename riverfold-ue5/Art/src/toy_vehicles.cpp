// Riverfold: vehicles of the toy world. Each one is something from a toy box or a kitchen, with real windows, doors and lamps.
#include "hull.h"
#include "rail_kit.h"
#include "ship_kit.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Enamel = Made(Surface::Metal, 0xFFFFFF, .22, true), Milk = Made(Surface::Metal, 0xFBF3E2, .3), Gold = Made(Surface::Metal, 0xE9B44A, .28), Pane = Made(Surface::Glass, 0x2C4452, .08), Ink = Made(Surface::Plain, 0x2A2730, .6);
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

void ButtonTub(Shape &s)
{
	constexpr double END = 5.2, BEAM = 4.78;
	Ends(s, END, BEAM, false); Under(s, BEAM, 2.9);
	auto shape = [](double grow) { Hull h; h.step = .5; h.levels = {{1.18, 4.50 + grow, -4.50 - grow, 1.18 + grow, .55}, {2.75, 4.72 + grow, -4.72 - grow, 1.42 + grow, .62}}; return h; };
	const Hull out = shape(0), in = shape(-.09);
	/* Staves: upright boards, each with a tone of its own. */
	Random r(9531);
	for (double k : {1.0, -1.0}) {
		std::vector<double> ts;
		for (double x = 4.1; x > -4.11; x -= .3) ts.push_back(out.OnSide(x, 2.0));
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
	s.Box({-4.35, -1.05, 1.20}, {4.35, 1.05, 1.36}, Wooden.Times(.6), .01);
	for (double z : {1.42, 2.46}) out.Band(s, z, z + .10, .02, Gold);
	/* Buttons are sewn on its sides. */
	for (double k : {1.0, -1.0}) for (int i = 0; i < 5; i++) {
		const double x = -3.4 + i * 1.7;
		Frame f; f.o = {x, k * 1.36, 1.98}; f.x = {1, 0, 0}; f.y = {0, 0, k > 0 ? -1.0 : 1.0}; f.z = {0, k, 0};
		ToyButton(s, f, .30, ToyPaint(i + (k > 0 ? 0 : 4)), 24);
	}
	/* Handles at its ends. */
	for (double k : {1.0, -1.0}) { const V3 ear[] = {{k * 4.66, -.42, 2.40}, {k * 4.80, -.34, 2.62}, {k * 4.86, 0, 2.68}, {k * 4.80, .34, 2.62}, {k * 4.66, .42, 2.40}}; s.Tube(ear, .05, .05, 10, Gold); }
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
	constexpr double FIRST = 2.36, LONG = 2.44;
	for (int i = 0; i < 3; i++) { const double x = -FIRST - i * LONG; add(x, 1.55, .98, 1.10, 1.08); add(x - .42, 1.62, 1.14, 1.38, 1.24); add(x - LONG / 2, 1.64, 1.17, 1.48, 1.28); add(x - LONG + .42, 1.62, 1.14, 1.38, 1.24); }
	add(-9.66, 1.55, 1.02, 1.16, 1.10);
	const Round body{cut};
	auto ring = [&](double x) { return x > -FIRST ? 0 : 1 + static_cast<int>((-x - FIRST) / LONG); };
	body.Skin(s, 40, [&](V3 p) { const int n = ring(p.x); return n == 0 ? Made(Surface::Plain, 0xF8ECD2, .5) : n % 2 ? Hide : Hide.Times(.72); });
	const Painting on = body.Paints(.14);
	for (int i = 0; i < 3; i++) {
		const double m = -FIRST - (i + .5) * LONG;
		const bool door = i != 1;
		if (door) for (double right : {1.0, -1.0}) {
			const auto slab = [&](double wide, double in, double out, double low, double high, const Paint &p, double round) { s.Box({m - wide, std::min(right * in, right * out), low}, {m + wide, std::max(right * in, right * out), high}, p, round); };
			slab(.62, 1.0, 1.215, .42, 2.46, Ink, .02); slab(.68, 1.0, 1.225, 2.44, 2.54, Gold, .02); slab(.66, .9, 1.24, .34, .42, Wooden, .01);
		}
		if (!door) for (double x : {-.48, .48}) Porthole(s, on, m + x, 1.98, .36, Gold);
		for (double x : {-.62, 0.0, .62}) if (!door) { Painting dot = on; dot.Spot(s, {m + x, 1.12, 0}, .13, .13, ToyPaint(1), 0, 14); }
		/* Little boots on both sides. */
		for (double x : {-.55, .55}) for (double k : {1.0, -1.0}) { if (door) continue; s.Blob({m + x + .05, k * .98, .28}, {.24, .16, .17}, 12, ToyPaint(0)); s.Bar({m + x, k * .95, .30}, {m + x, k * .92, .66}, .10, .12, 10, ToyPaint(0)); }
	}
	s.Box({-6.75, -.55, 3.0}, {-5.3, .55, 3.13}, Wooden, .03); // The pantograph stands on it.
	{
		/* Its eyes are the windscreen, and the lamps are its cheeks. */
		for (double k : {1.0, -1.0}) {
			s.Blob({-.42, k * .48, 2.18}, {.26, .40, .44}, 26, Milk.Times(1.05)); s.Blob({-.24, k * .44, 2.18}, {.16, .28, .32}, 22, Pane); s.Blob({-.10, k * .36, 2.30}, {.035, .07, .08}, 10, Milk);
			RoundLamp(s, {-.17, k * .62, 1.42}, .14, .12, Gold, Light);
			s.Blob({-.42, k * .86, 1.66}, {.10, .16, .12}, 12, ToyPaint(7));
			const V3 feeler[] = {{-1.15, k * .45, 2.80}, {-1.00, k * .62, 3.10}, {-.72, k * .74, 3.24}}; s.Tube(feeler, .035, .03, 8, Ink); s.Blob(feeler[2], {.12, .12, .12}, 14, ToyPaint(1));
		}
		std::vector<V3> smile; for (int i = -7; i <= 7; i++) smile.push_back({-.17 - .0062 * i * i, i * .055, 1.30 + .0040 * i * i}); s.Tube(smile, .03, .03, 7, Ink);
		s.Blob({-.03, 0, 1.68}, {.08, .11, .09}, 14, ToyPaint(0));
		for (double k : {1.0, -1.0}) { Shape side; for (double x : {-1.55}) { Painting p = on; p.lift = .022; p.Spot(side, {x, 2.05, 0}, .38, .44, Gold); p.lift = .036; p.Spot(side, {x, 2.05, 0}, .30, .36, Pane); } for (const Triangle &t : side.triangles) if (t.p[0].y * k > 0) s.Tri(t.p[0], t.p[1], t.p[2], t.n[0], t.n[1], t.n[2], t.paint); }
	}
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

} // namespace

void MakeToyVehicle(Shape &s, int index)
{
	switch (index) {
		case piece::TOY_AXLE: Axle(s); break;
		case piece::TOY_BOGIE: Bogie(s); break;
		case piece::TOY_WHEEL: Wheel(s); break;
		case piece::TEAPOT: Teapot(s); break;
		case piece::BISCUIT_COACH: BiscuitCoach(s); break;
		case piece::BUTTON_TUB: ButtonTub(s); break;
		case piece::BOOT_BUS: Boot(s); break;
		case piece::BLOCK_TRUCK: BlockTruck(s); break;
		case piece::CENTIPEDE: Centipede(s); break;
		case piece::PAPER_BOAT: PaperBoat(s); break;
		default: PaperDart(s); break;
	}
}

} // namespace rv::art
