// Riverfold: models of trains. x points forward, y to the left, and z = 0 is the top of the rails.
#include "kit.h"
#include "rvart/train.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Livery = Made(Surface::Metal, 0xFFFFFF, .38, true), Black = Made(Surface::Metal, 0x2B2C2F, .5), Lining = Made(Surface::Plain, 0xF0D9A0, .5), Signal = Made(Surface::Plain, 0xB8372C, .5), Copper = Made(Surface::Metal, 0xC97B4A, .3), Steel = Made(Surface::Metal, 0xB9B6AE, .28), Cream = Made(Surface::Plain, 0xF4EAD2, .5), Night = Made(Surface::Plain, 0x1E1B1A, .9), Stuff = Made(Surface::Stone, 0xFFFFFF, .85, true), Roofing = Made(Surface::Cloth, 0xD8D2C4, .8);

/** Axes for a round thing that lies along x, or along y. */
Frame AlongX(const Frame &g) { Frame f = g; f.x = g.y; f.y = g.z; f.z = g.x; return f; }
Frame AlongY(const Frame &g) { Frame f = g; f.x = g.z; f.y = g.x; f.z = g.y; return f; }

/** Smooth sheet that follows places in y and z, from right to left over the top, from x0 to x1. It has a thickness. */
void Sheet(Shape &s, const std::vector<V3> &line, double x0, double x1, double thick, const Paint &paint, const Paint &below)
{
	const int n = static_cast<int>(line.size());
	std::vector<V3> out(n);
	for (int i = 0; i < n; i++) { const V3 d = Norm(line[std::min(i + 1, n - 1)] - line[std::max(i - 1, 0)]); out[i] = {0, d.z, -d.y}; }
	const double turn = out[n / 2].z >= 0 ? 1 : -1;
	auto at = [&](int i, double x, double in) { V3 p = line[i] - out[i] * (turn * in); p.x = x; return p; };
	for (int i = 0; i + 1 < n; i++) {
		const V3 a = out[i] * turn, b = out[i + 1] * turn;
		if (turn < 0) {
			s.Quad({at(i, x0, 0), at(i, x1, 0), at(i + 1, x1, 0), at(i + 1, x0, 0)}, {a, a, b, b}, paint);
			s.Quad({at(i, x1, thick), at(i, x0, thick), at(i + 1, x0, thick), at(i + 1, x1, thick)}, {-a, -a, -b, -b}, below);
		} else {
			s.Quad({at(i, x1, 0), at(i, x0, 0), at(i + 1, x0, 0), at(i + 1, x1, 0)}, {a, a, b, b}, paint);
			s.Quad({at(i, x0, thick), at(i, x1, thick), at(i + 1, x1, thick), at(i + 1, x0, thick)}, {-a, -a, -b, -b}, below);
		}
		const V3 p[] = {at(i, x1, 0), at(i + 1, x1, 0), at(i + 1, x1, thick), at(i, x1, thick)}, q[] = {at(i, x0, 0), at(i + 1, x0, 0), at(i + 1, x0, thick), at(i, x0, thick)};
		const bool ahead = Cross(p[1] - p[0], p[2] - p[0]).x > 0;
		if (ahead) { s.Quad(p[0], p[1], p[2], p[3], paint); s.Quad(q[3], q[2], q[1], q[0], paint); } else { s.Quad(p[3], p[2], p[1], p[0], paint); s.Quad(q[0], q[1], q[2], q[3], paint); }
	}
	for (int i : {0, n - 1}) { // The two long edges.
		const V3 a = at(i, x0, 0), b = at(i, x1, 0), c = at(i, x1, thick), d = at(i, x0, thick), way = i == 0 ? line[0] - line[1] : line[n - 1] - line[n - 2];
		if (Dot(Cross(b - a, c - a), way) > 0) s.Quad(a, b, c, d, paint); else s.Quad(d, c, b, a, paint);
	}
}

/** Half round roof over a width, as places for Sheet. */
std::vector<V3> Arc(double half, double foot, double rise, int parts)
{
	std::vector<V3> out;
	for (int i = 0; i <= parts; i++) { const double t = Pi * i / parts; out.push_back({0, -half * std::cos(t), foot + rise * std::pow(std::sin(t), .75)}); }
	return out;
}

/** Thin painted lines around a panel on a side. `k` is 1 on the left and -1 on the right. */
void Lined(Shape &s, double k, double y, double x0, double x1, double z0, double z1, const Paint &paint = Lining, double wide = .022)
{
	const double a = std::min(k * (y - .01), k * (y + .006)), b = std::max(k * (y - .01), k * (y + .006));
	for (double z : {z0, z1}) s.Box({x0, a, z - wide / 2}, {x1, b, z + wide / 2}, paint, .002);
	for (double x : {x0, x1}) s.Box({x - wide / 2, a, z0}, {x + wide / 2, b, z1}, paint, .002);
}

void Rivets(Shape &s, V3 a, V3 b, V3 out, int count, const Paint &paint)
{
	for (int i = 0; i < count; i++) { const V3 p = Mix(a, b, (i + .5) / count); s.Bar(p, p + out * .012, .014, .008, 6, paint); }
}

/** Buffers, a hook and a hose at an end of a vehicle. `end` is where the buffers of two vehicles touch. */
void Ends(Shape &s, double end, double beam, bool red)
{
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		s.Box({beam - .12, -1.28, .84}, {beam, 1.28, 1.26}, red ? Signal : Black, .02);
		for (double y : {-.87, .87}) {
			{ const Placed along(s, AlongX(s.at.Moved({beam, y, 1.05}))); s.Lathe({0, 0, 0}, {{.17, 0}, {.17, .03}, {.12, .05}, {.105, end - beam - .16}, {.07, end - beam - .15}, {.07, end - beam - .05}, {.20, end - beam - .045}, {.215, end - beam - .02}, {.12, end - beam - .002}, {0, end - beam}}, 20, Black); }
			for (double u : {-.12, .12}) for (double v : {-.12, .12}) s.Bar({beam, y + u, 1.05 + v}, {beam + .025, y + u, 1.05 + v}, .02, .018, 6, Black.Times(1.5));
		}
		s.Box({beam, -.045, 1.0}, {beam + .20, .045, 1.11}, Black, .01);
		std::vector<V3> hook;
		for (int i = 0; i <= 12; i++) { const double t = -Pi / 2 + i * Pi * 1.3 / 12; hook.push_back({beam + .20 + .07 * std::cos(t), 0, 1.09 + .07 * std::sin(t)}); }
		s.Tube(hook, .028, .02, 8, Black);
		/* Links that meet those of the next vehicle. */
		for (int i = 0; i < 3; i++) {
			std::vector<V3> link;
			const double x = beam + .27 + i * (end - beam - .25) / 3, z = 1.03 - i * .055;
			for (int j = 0; j <= 14; j++) { const double t = 2 * Pi * j / 14, u = .10 * std::cos(t), v = .038 * std::sin(t); link.push_back(i % 2 == 0 ? V3{x + u, v, z} : V3{x + u, 0, z + v}); }
			s.Tube(link, .016, .016, 6, Black.Times(1.3));
		}
		const V3 hose[] = {{beam, .38, 1.12}, {beam + .13, .38, 1.13}, {beam + .22, .39, 1.0}, {beam + .23, .38, .82}, {beam + .16, .34, .70}, {beam + .06, .28, .72}};
		s.Tube(hose, .036, .036, 8, Night);
	}
}

/** Lamp on a stand, with a glass that looks forward. */
void HeadLamp(Shape &s, V3 at, double k)
{
	const Placed placed(s, k > 0 ? s.at.Moved(at) : s.at.Moved(at).Turned(Pi));
	s.Box({-.11, -.10, -.13}, {.07, .10, .12}, Cream, .02);
	s.Bar({.06, 0, 0}, {.11, 0, 0}, .092, .098, 18, Brass);
	s.Bar({.10, 0, 0}, {.118, 0, 0}, .078, .06, 18, Light);
	s.Lathe({-.02, 0, .115}, {{.07, 0}, {.06, .05}, {.08, .055}, {.03, .09}, {0, .10}}, 12, Brass);
	const V3 grip[] = {{-.02, -.08, .12}, {-.02, -.07, .22}, {-.02, 0, .26}, {-.02, .07, .22}, {-.02, .08, .12}};
	s.Tube(grip, .009, .009, 6, Black);
}

/** Two wheels on an axle along y. `crank` is the reach of its cranks, or 0. The left crank points up and the right one forward. */
void Axle(Shape &s, double radius, int spokes, double crank, const Paint &paint)
{
	for (double k : {1.0, -1.0}) {
		const Frame g = AlongY(s.at.Moved({0, k * .75, 0}));
		const Placed placed(s, g); // Here z points to the left, x up and y forward.
		auto z = [&](double out) { return k * out; };
		auto ring = [&](std::vector<Shape::Ring> r, int sides, const Paint &p) {
			if (k < 0) { std::reverse(r.begin(), r.end()); for (auto &q : r) q.z = -q.z; }
			for (size_t i = 0; i + 1 < r.size(); i++) s.Lathe({0, 0, 0}, {r[i], r[i + 1]}, sides, p);
		};
		/* The tyre: a flange on the inside, and a tread that shines. */
		const double in = radius * .87;
		ring({{in, -.075}, {radius + .032, -.075}, {radius + .034, -.055}, {radius + .004, -.035}, {radius - .004, .065}, {in + .01, .070}, {in, .055}, {in, -.075}}, 44, Steel);
		ring({{in - .06, -.05}, {in + .005, -.05}, {in + .005, .045}, {in - .06, .045}, {in - .06, -.05}}, 36, paint);
		ring({{0, -.09}, {radius * .2, -.09}, {radius * .2, .10}, {radius * .13, .12}, {0, .12}}, 20, paint);
		for (int i = 0; i < spokes; i++) {
			const double t = 2 * Pi * (i + .5) / spokes;
			const V3 d{std::cos(t), std::sin(t), 0}, side{-d.y, d.x, 0};
			s.Beam(d * (radius * .15), d * (in - .03), side, radius * .075, .055, paint, .012);
		}
		if (crank <= 0) continue;
		const V3 way = k > 0 ? V3{1, 0, 0} : V3{0, 1, 0}, across{-way.y, way.x, 0};
		const double a = std::min(z(.05), z(.125)), b = std::max(z(.05), z(.125));
		{ Frame f = s.at; f.x = s.at.Way(way); f.y = s.at.Way(across); const Placed arm(s, f); s.Box({-.16, -.14, a}, {crank + .11, .14, b}, paint, .04);
			/* Weight on the other side. */
			Frame flat = f;
			flat.x = f.z; flat.y = f.x; flat.z = f.y;
			const Placed weight(s, flat);
			std::vector<V3> o;
			for (int i = 0; i <= 12; i++) { const double t = Pi + (i / 6.0 - 1) * .92; o.push_back({0, (in - .04) * std::cos(t), (in - .04) * std::sin(t)}); }
			s.Plate(o, a * .8, b * .8, paint);
		}
		s.Bar(way * crank + V3{0, 0, z(.10)}, way * crank + V3{0, 0, z(.42)}, .058, .058, 14, Steel);
		s.Bar(way * crank + V3{0, 0, z(.40)}, way * crank + V3{0, 0, z(.44)}, .085, .075, 14, Steel);
	}
	s.Bar({0, -.75, 0}, {0, .75, 0}, radius > .6 ? .095 : .075, radius > .6 ? .095 : .075, 14, Steel);
}

void Coupling(Shape &s)
{
	/* Joins the three cranks on the left side. Its middle pin is at x = 0. */
	constexpr double Y0 = .915, Y1 = .985, STEP = 1.9;
	for (double k : {-1.0, 1.0}) s.Box({k > 0 ? .06 : -STEP + .06, Y0 + .01, -.052}, {k > 0 ? STEP - .06 : -.06, Y1 - .01, .052}, Steel, .014);
	for (double x : {-STEP, 0.0, STEP}) { s.Bar({x, Y0, 0}, {x, Y1, 0}, .115, .115, 20, Steel); s.Bar({x, Y1 - .002, 0}, {x, Y1 + .012, 0}, .075, .07, 14, Brass); s.Bar({x, .95, .10}, {x, .95, .155}, .028, .022, 8, Brass); }
	for (double x : {-STEP / 2, STEP / 2}) for (double y : {Y0 + .006, Y1 - .006}) s.Box({x - .72, y - .007, -.022}, {x + .72, y + .007, .022}, Signal, .003);
}

void Rod(Shape &s)
{
	/* From the crank pin at 0 to the cross head at x = 2.5. It fits on both sides. */
	s.Beam({.08, 0, 0}, {2.44, 0, 0}, {0, 1, 0}, .055, .115, Steel, .014);
	s.Bar({0, -.055, 0}, {0, .055, 0}, .135, .135, 22, Steel);
	s.Box({-.16, -.045, -.11}, {.10, .045, .11}, Steel, .02);
	s.Bar({2.5, -.05, 0}, {2.5, .05, 0}, .095, .095, 16, Steel);
	for (double k : {-1.0, 1.0}) { s.Bar({0, k * .054, 0}, {0, k * .072, 0}, .075, .068, 14, Brass); s.Box({.34, k * .033 - .006, -.024}, {2.2, k * .033 + .006, .024}, Signal, .003); }
	s.Bar({0, 0, .12}, {0, 0, .18}, .03, .022, 8, Brass);
}

void Piston(Shape &s)
{
	/* Cross head at x = 0, with its rod into the cylinder. */
	s.Box({-.15, -.055, -.135}, {.17, .055, .135}, Steel, .02);
	for (double z : {-.155, .155}) s.Box({-.19, -.07, z - .028}, {.21, .07, z + .028}, Black.Times(1.4), .012);
	for (double k : {-1.0, 1.0}) s.Bar({0, k * .05, 0}, {0, k * .085, 0}, .06, .055, 12, Brass);
	s.Bar({.15, 0, 0}, {1.35, 0, 0}, .038, .038, 12, Steel);
}

/** Someone at work: a head, a cap and a coat. */
void Person(Shape &s, V3 at, double yaw, uint32_t coat, uint32_t cap)
{
	const Placed placed(s, s.at.Moved(at).Turned(yaw));
	const Paint c = Made(Surface::Cloth, coat, .85), skin = Made(Surface::Plain, 0xE0A987, .6);
	s.Lathe({0, 0, 0}, {{.0, 0}, {.17, 0}, {.20, .35}, {.21, .52}, {.13, .64}, {.06, .68}}, 14, c);
	for (double k : {-1.0, 1.0}) { const V3 arm[] = {{0, k * .20, .55}, {.08, k * .25, .38}, {.24, k * .22, .30}, {.36, k * .20, .32}}; s.Tube(arm, .065, .05, 9, c); s.Blob({.40, k * .195, .325}, {.05, .045, .045}, 8, skin); }
	s.Blob({.01, 0, .81}, {.11, .10, .13}, 14, skin);
	s.Blob({.115, 0, .80}, {.025, .018, .022}, 6, skin);
	const Paint hat = Made(Surface::Cloth, cap, .8);
	s.Lathe({.0, 0, .87}, {{.112, 0}, {.135, .03}, {.13, .08}, {0, .10}}, 14, hat);
	s.Box({.06, -.08, .865}, {.19, .08, .885}, hat, .008);
	s.Tube(std::vector<V3>{{-.08, -.09, .67}, {.09, -.05, .665}, {.09, .05, .665}, {-.08, .09, .67}}, .03, .03, 7, Signal);
}

void Kestrel(Shape &s)
{
	constexpr double BEAM = 5.72, END = 6.15, DECK = 1.70, BOILER = 2.50;
	/* Frames, beams and the deck above the wheels. */
	for (double k : {-1.0, 1.0}) {
		s.Box({-5.6, k * .60 - .03, .72}, {5.6, k * .60 + .03, 1.62}, Black, .01);
		for (double x : {-1.9, 0.0, 1.9}) { s.Box({x - .17, k * .60 - .05, .58}, {x + .17, k * .60 + .05, 1.06}, Black.Times(1.3), .015); }
		for (double x : {-.95, .95}) for (int i = 0; i < 4; i++) s.Box({x - .48 + i * .08, k * .56 - .03, 1.14 + i * .035}, {x + .48 - i * .08, k * .56 + .03, 1.17 + i * .035}, Black.Times(1.5), .004); // Springs.
		s.Box({-5.68, k * 1.02 - .36, DECK - .055}, {5.3, k * 1.02 + .36, DECK}, Livery.Times(.85), .012);
		s.Box({-5.68, k * 1.37 - .018, DECK - .16}, {5.3, k * 1.37 + .018, DECK + .005}, Signal, .01);
		/* Down to the front beam in a bend. */
		std::vector<V3> bend;
		for (int i = 0; i <= 6; i++) { const double t = Pi / 2 * i / 6; bend.push_back({5.3 + .30 * std::sin(t), k * 1.02, DECK - .03 - .30 * (1 - std::cos(t))}); }
		for (int i = 0; i < 6; i++) s.Beam(bend[i], bend[i + 1], {0, 1, 0}, .72, .045, Livery.Times(.85), .006);
		s.Box({5.57, k * 1.02 - .36, 1.24}, {5.63, k * 1.02 + .36, 1.42}, Livery.Times(.85), .01);
		/* Cylinder, with its bright covers, and the bars that lead the cross head. */
		{ const Placed along(s, AlongX(s.at.Moved({3.32, k * 1.20, .80})));
			s.Lathe({0, 0, 0}, {{0, -.05}, {.09, -.05}, {.10, .0}, {.25, .0}, {.27, .04}, {.27, .10}, {.245, .12}, {.245, 1.08}, {.27, 1.10}, {.27, 1.16}, {.25, 1.20}, {.12, 1.21}, {.10, 1.26}, {0, 1.27}}, 28, Livery);
			for (double z : {.16, 1.02}) s.Lathe({0, 0, z}, {{.244, -.02}, {.254, -.02}, {.254, .02}, {.244, .02}}, 28, Brass);
			for (int i = 0; i < 10; i++) { const double t = 2 * Pi * i / 10; s.Bar({.19 * std::cos(t), .19 * std::sin(t), 1.19}, {.19 * std::cos(t), .19 * std::sin(t), 1.225}, .017, .015, 6, Steel); } }
		s.Box({3.40, k * 1.08 - .25, .98}, {4.44, k * 1.08 + .25, 1.42}, Livery, .05);
		s.Box({3.45, k * .75 - .15, 1.10}, {4.35, k * .75 + .15, 1.64}, Black, .03);
		for (double z : {-.205, .205}) s.Box({1.92, k * 1.20 - .045, .80 + z - .022}, {3.36, k * 1.20 + .045, .80 + z + .022}, Steel, .008);
		s.Box({1.90, k * 1.20 - .06, .54}, {1.97, k * 1.20 + .06, 1.62}, Black, .01);
		/* Steps, sand pipes and brake shoes. */
		for (double x : {-2.75, 5.05}) { for (double u : {-.17, .17}) s.Box({x + u - .015, k * 1.30 - .02, .50}, {x + u + .015, k * 1.30 + .02, DECK - .05}, Black, .006); for (double z : {.50, 1.0}) s.Box({x - .19, k * 1.27 - .12, z}, {x + .19, k * 1.27 + .12, z + .03}, Oak, .008); }
		for (double x : {-2.84, 2.84}) { const V3 pipe[] = {{x * .75, k * .84, 1.64}, {x * .92, k * .80, 1.35}, {x * .98, k * .75, .6}, {x * .955, k * .75, .12}}; s.Tube(pipe, .022, .02, 7, Copper); }
		/* Side tanks, with lines around them and a name in brass. */
		s.Box({-1.95, k * 1.05 - .33, DECK}, {2.35, k * 1.05 + .33, 2.72}, Livery, .06);
		Lined(s, k, 1.38, -1.80, 2.20, DECK + .13, 2.60);
		Lined(s, k, 1.38, -1.74, 2.14, DECK + .19, 2.54, Signal, .012);
		s.Box({-.45, std::min(k * 1.37, k * 1.40), 2.07}, {.85, std::max(k * 1.37, k * 1.40), 2.27}, Brass, .008);
		s.Box({-.42, std::min(k * 1.39, k * 1.408), 2.095}, {.82, std::max(k * 1.39, k * 1.408), 2.245}, Signal, .003); // The game writes the name here.
		Rivets(s, {-1.9, k * 1.38, 2.665}, {2.3, k * 1.38, 2.665}, {0, k, 0}, 42, Livery);
		s.Bar({1.6, k * 1.05, 2.72}, {1.6, k * 1.05, 2.82}, .19, .18, 16, Livery.Times(.85)); // Lid to fill it.
		s.Box({1.42, k * 1.05 - .02, 2.82}, {1.82, k * 1.05 + .02, 2.85}, Black, .006);
		const V3 rail[] = {{2.9, k * .80, 2.68}, {3.1, k * .83, 2.72}, {5.0, k * .83, 2.72}, {5.2, k * .72, 2.72}};
		s.Tube(rail, .018, .018, 8, Steel);
		for (double x : {3.2, 4.1, 4.95}) s.Bar({x, k * .70, 2.68}, {x, k * .83, 2.72}, .014, .018, 6, Steel);
	}
	s.Box({-5.5, -.62, 1.10}, {5.4, .62, 1.58}, Black.Times(.8), .02);
	Ends(s, END, BEAM, true);
	/* Boiler, smoke box and its door. */
	{
		const Placed along(s, AlongX(s.at.Moved({0, 0, BOILER})));
		s.Lathe({0, 0, 0}, {{.72, -2.1}, {.72, 4.02}, {.0, 4.02}}, 48, Livery);
		for (double x : {-1.2, .4, 1.9, 3.05, 3.98}) s.Lathe({0, 0, x}, {{.718, -.03}, {.733, -.03}, {.733, .03}, {.718, .03}}, 48, x < 0 || x > 3.9 ? Brass : Lining);
		s.Lathe({0, 0, 4.02}, {{.72, 0}, {.76, .01}, {.76, 1.12}, {.73, 1.16}, {.62, 1.17}, {.61, 1.20}, {.56, 1.24}, {.35, 1.31}, {.0, 1.34}}, 48, Black);
		for (int i = 0; i < 30; i++) { const double t = 2 * Pi * i / 30; s.Bar({.69 * std::cos(t), .69 * std::sin(t), 5.17}, {.69 * std::cos(t), .69 * std::sin(t), 5.20}, .015, .01, 6, Black.Times(1.5)); }
		s.Lathe({0, 0, 5.33}, {{.07, 0}, {.07, .06}, {0, .07}}, 14, Steel);
	}
	for (int i = 0; i < 2; i++) { const double t = i * 1.9 + .5; s.Bar({5.41, 0, BOILER}, {5.42, .26 * std::cos(t), BOILER + .26 * std::sin(t)}, .016, .02, 7, Steel); }
	for (double z : {-.28, .28}) s.Box({5.21, -.02, BOILER + z - .035}, {5.36, .63, BOILER + z + .035}, Black.Times(1.4), .01);
	s.Box({4.15, -.55, 1.55}, {5.05, .55, 2.0}, Black, .04); // Saddle.
	s.Box({5.30, -.30, BOILER - .52}, {5.33, .30, BOILER - .36}, Brass, .005);
	/* On top: a chimney with a copper cap, a dome of brass, a box for sand, valves and a whistle. */
	s.Lathe({4.70, 0, BOILER + .68}, {{.34, 0}, {.27, .08}, {.225, .18}, {.205, .30}, {.215, .72}}, 28, Black);
	s.Lathe({4.70, 0, BOILER + 1.36}, {{.215, 0}, {.26, .04}, {.285, .10}, {.285, .15}, {.25, .20}, {.19, .20}, {.17, .05}, {.17, -.4}}, 28, Copper);
	s.Bar({4.70, 0, BOILER + .95}, {4.70, 0, BOILER + 1.0}, .17, .17, 20, Night);
	s.Lathe({1.35, 0, BOILER + .66}, {{.42, 0}, {.34, .08}, {.31, .18}, {.31, .46}, {.27, .60}, {.16, .70}, {0, .73}}, 30, Brass);
	s.Lathe({3.05, 0, BOILER + .66}, {{.36, 0}, {.29, .07}, {.27, .15}, {.27, .36}, {.30, .37}, {.30, .41}, {.10, .47}, {0, .50}}, 26, Livery);
	s.Lathe({-.55, 0, BOILER + .69}, {{.22, 0}, {.17, .05}, {.17, .20}, {.20, .22}, {.20, .26}, {0, .27}}, 20, Brass);
	for (double y : {-.09, .09}) s.Lathe({-.55, y, BOILER + .94}, {{.05, 0}, {.05, .16}, {.065, .17}, {.065, .20}, {.02, .24}, {0, .25}}, 12, Copper);
	s.Lathe({-1.55, .28, BOILER + .60}, {{.025, 0}, {.025, .25}, {.05, .26}, {.05, .40}, {.02, .43}, {0, .45}}, 12, Brass);
	/* Pipes along the boiler. */
	{ const V3 pipe[] = {{-1.9, .69, 2.86}, {2.6, .69, 2.86}, {3.4, .73, 2.70}, {4.1, .79, 2.40}}; s.Tube(pipe, .025, .025, 8, Copper); }
	/* Cab: sides with a window, a bent roof, and a front and back with round windows. */
	constexpr double FRONT = -1.95, BACK = -3.95, WAIST = 2.62, EAVES = 3.42;
	for (double k : {-1.0, 1.0}) {
		auto side = [&](double x0, double x1, double z0, double z1, const Paint &p) { s.Box({x0, k * 1.36 - .025, z0}, {x1, k * 1.36 + .025, z1}, p, .012); };
		side(BACK, FRONT, DECK, WAIST, Livery);
		side(BACK, BACK + .30, WAIST - .02, EAVES, Livery);
		side(FRONT - .26, FRONT, WAIST - .02, EAVES, Livery);
		side(BACK, FRONT, EAVES - .12, EAVES + .06, Livery);
		side(BACK + .28, FRONT - .24, WAIST - .03, WAIST + .03, Oak); // To lean on.
		Lined(s, k, 1.385, BACK + .12, FRONT - .12, DECK + .13, WAIST - .12);
		s.Box({-3.35, std::min(k * 1.37, k * 1.40), 2.05}, {-2.55, std::max(k * 1.37, k * 1.40), 2.30}, Brass, .01); // Number.
		for (double x : {BACK + .34, FRONT - .30}) { s.Bar({x, k * 1.44, DECK + .15}, {x, k * 1.44, WAIST + .25}, .018, .018, 8, Steel); for (double z : {DECK + .18, WAIST + .22}) s.Bar({x, k * 1.37, z}, {x, k * 1.44, z}, .014, .014, 6, Steel); }
		/* Bunker behind the cab. */
		s.Box({-5.55, k * 1.33 - .03, DECK}, {BACK + .01, k * 1.33 + .03, 2.95}, Livery, .015);
		Lined(s, k, 1.36, -5.42, BACK - .13, DECK + .13, 2.80);
		s.Box({-5.58, k * 1.36 - .035, 2.93}, {BACK, k * 1.36 + .035, 3.0}, Livery.Times(.8), .015);
	}
	for (double x : {FRONT - .03, BACK + .03}) {
		const Placed placed(s, s.at.Moved({x, 0, 0}));
		std::vector<V3> o{{0, 1.34, DECK}, {0, 1.34, EAVES}};
		for (int i = 1; i < 12; i++) { const double t = Pi * i / 12; o.push_back({0, 1.34 * std::cos(t), EAVES + .44 * std::pow(std::sin(t), .75)}); }
		o.push_back({0, -1.34, EAVES});
		o.push_back({0, -1.34, DECK});
		std::reverse(o.begin(), o.end());
		s.Plate(o, -.025, .025, Livery.Times(.92));
		for (double y : {-.80, .80}) { const Placed glass(s, AlongX(s.at.Moved({0, y, 3.34}))); s.Lathe({0, 0, 0}, {{0, -.034}, {.17, -.034}, {.21, -.045}, {.225, -.02}, {.225, .02}, {.21, .045}, {.17, .034}, {0, .034}}, 24, Brass); s.Bar({0, 0, -.045}, {0, 0, .045}, .165, .165, 24, Glass); }
	}
	Sheet(s, Arc(1.50, EAVES + .02, .50, 18), BACK - .30, FRONT + .30, .05, Roofing, Cream);
	for (double x : {BACK - .1, -2.95, FRONT + .1}) { std::vector<V3> rib = Arc(1.48, EAVES + .04, .51, 14); for (V3 &p : rib) p.x = x; s.Tube(rib, .02, .02, 6, Roofing.Times(.8)); }
	s.Box({-3.35, -.35, EAVES + .49}, {-2.55, .35, EAVES + .57}, Roofing.Times(.85), .02);
	s.Box({BACK, -1.30, DECK - .02}, {FRONT, 1.30, DECK + .04}, Oak, .01);
	/* The back of the boiler, with gauges and a fire door. */
	{ const Placed along(s, AlongX(s.at.Moved({FRONT - .12, 0, BOILER}))); s.Lathe({0, 0, 0}, {{0, -.12}, {.55, -.12}, {.66, -.04}, {.66, .05}}, 30, Black); for (double y : {-.28, 0.0, .28}) { s.Bar({y, .30, -.18}, {y, .30, -.11}, .09, .09, 14, Brass); s.Bar({y, .30, -.185}, {y, .30, -.17}, .072, .072, 14, Cream); } s.Bar({0, -.30, -.16}, {0, -.30, -.11}, .19, .19, 16, Iron); }
	Person(s, {-2.95, .86, 2.02}, .25, 0x35506E, 0x2A3140);
	Person(s, {-3.35, -.72, 1.98}, 2.6, 0x7A5236, 0x4E3627);
	/* Back wall and floor of the bunker. */
	s.Box({-5.58, -1.33, DECK}, {-5.52, 1.33, 2.95}, Livery, .012);
	s.Box({-5.55, -1.31, 2.40}, {BACK, 1.31, 2.46}, Night, .01);
	for (double y : {-.95, .95}) { HeadLamp(s, {5.50, y, 1.62}, 1); HeadLamp(s, {-5.62, y, 1.86}, -1); }
	for (double k : {-1.0, 1.0}) s.Box({-5.72, k * .95 - .06, 1.66}, {-5.52, k * .95 + .06, 1.73}, Black, .01);
	/* Ladder to the coal. */
	for (double y : {-.2, .2}) s.Bar({-5.66, y, 1.3}, {-5.66, y, 2.98}, .016, .016, 6, Steel);
	for (int i = 0; i < 6; i++) s.Bar({-5.66, -.2, 1.42 + i * .28}, {-5.66, .2, 1.42 + i * .28}, .014, .014, 6, Steel);
}

/** Lumps or grain on a surface of 2 * hx by 2 * hy that is highest in the middle. z = 0 is its edge. */
void Mound(Shape &s, double hx, double hy, double rise, int lumps, double size, const Paint &paint, bool ripples, uint64_t seed)
{
	Random r(seed);
	const int nx = static_cast<int>(hx * (ripples ? 10 : 5)), ny = ripples ? 22 : 12;
	auto high = [&](double x, double y) {
		const double u = x / hx, v = y / hy, wave = ripples ? .02 * std::sin(x * 9 + std::sin(y * 3)) + .03 * std::sin(x * 1.7 + 1) : .05 * std::sin(x * 4 + y * 2) + .04 * std::sin(y * 7 - x);
		return (rise * (.80 + .20 * std::cos(x * 2.6)) + wave) * (1 - u * u * u * u) * (1 - std::abs(v) * v * v * .9 - .1 * v * v);
	};
	auto out = [&](double x, double y) { return Norm({(high(x - .03, y) - high(x + .03, y)) / .06, (high(x, y - .03) - high(x, y + .03)) / .06, 1}); };
	for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) {
		const double x0 = -hx + 2 * hx * i / nx, x1 = -hx + 2 * hx * (i + 1) / nx, y0 = -hy + 2 * hy * k / ny, y1 = -hy + 2 * hy * (k + 1) / ny;
		s.Quad({V3{x0, y0, high(x0, y0)}, V3{x1, y0, high(x1, y0)}, V3{x1, y1, high(x1, y1)}, V3{x0, y1, high(x0, y1)}}, {out(x0, y0), out(x1, y0), out(x1, y1), out(x0, y1)}, Vary(paint, r, ripples ? .06 : .12));
	}
	for (int i = 0; i < lumps; i++) {
		const double x = r.Around(hx - size), y = r.Around(hy - size), q = size * r.In(.45, 1.1), z = high(x, y) + q * .15, yaw = r.In(0, Pi);
		V3 p[5];
		for (int k = 0; k < 4; k++) { const double t = yaw + k * Pi / 2, u = r.In(.8, 1.2); p[k] = V3{x + q * u * std::cos(t), y + q * u * std::sin(t), z - q * .2}; }
		p[4] = {x + r.Around(q * .4), y + 0, z + q * .8};
		for (int k = 0; k < 4; k++) s.Tri(p[k], p[(k + 1) % 4], p[4], Vary(paint, r, .16));
	}
}

void Bogie(Shape &s)
{
	/* Frame for two axles at x = -1.1 and 1.1. The body rests on its middle. */
	for (double k : {-1.0, 1.0}) {
		s.Box({-1.55, k * .98 - .035, .56}, {1.55, k * .98 + .035, .70}, Black, .012);
		s.Box({-.55, k * .98 - .03, .34}, {.55, k * .98 + .03, .44}, Black, .012);
		for (double e : {-1.0, 1.0}) {
			s.Beam({e * .50, k * .98, .39}, {e * .82, k * .98, .60}, {0, 1, 0}, .06, .10, Black, .01);
			/* Box for the end of an axle, with a lid. */
			s.Box({e * 1.1 - .13, k * 1.00 - .09, .30}, {e * 1.1 + .13, k * 1.00 + .09, .62}, Black.Times(1.25), .025);
			s.Box({e * 1.1 - .09, std::min(k * 1.08, k * 1.11), .36}, {e * 1.1 + .09, std::max(k * 1.08, k * 1.11), .54}, Black.Times(1.6), .015);
			s.Box({e * .60 - .03, k * .75 - .05, .28}, {e * .60 + .03, k * .75 + .05, .64}, Black.Times(1.3), .012); // Brake shoe.
		}
		for (double x : {-.26, 0.0, .26}) { std::vector<V3> coil; for (int i = 0; i <= 40; i++) { const double t = i * Pi / 5; coil.push_back({x + .075 * std::cos(t), k * .98 + .075 * std::sin(t), .44 + .13 * i / 40}); } s.Tube(coil, .016, .016, 5, Signal); }
	}
	s.Box({-.24, -1.05, .66}, {.24, 1.05, .84}, Black, .02);
	s.Lathe({0, 0, .83}, {{.30, 0}, {.30, .06}, {.18, .10}, {0, .10}}, 20, Steel);
	for (double x : {-1.5, 1.5}) s.Box({x - .05, -.98, .56}, {x + .05, .98, .68}, Black, .012);
}

/** Long beams below a wagon, with rods that hold them straight. */
void Under(Shape &s, double beam, double pivot)
{
	for (double k : {-1.0, 1.0}) {
		s.Box({-beam + .1, k * 1.12 - .05, .96}, {beam - .1, k * 1.12 + .05, 1.20}, Black, .015);
		s.Box({-beam + .1, k * .32 - .05, .98}, {beam - .1, k * .32 + .05, 1.20}, Black, .012);
	}
	for (double x : {-pivot, pivot}) s.Box({x - .28, -1.12, .94}, {x + .28, 1.12, 1.16}, Black, .02);
}

void Coach(Shape &s)
{
	constexpr double END = 9.35, BEAM = 8.90, HX = 8.86, HY = 1.40, FLOOR = 1.18, WAIST = 2.14, TOP = 3.02, EAVES = 3.24;
	Under(s, BEAM, 6.1);
	Ends(s, END, BEAM, false);
	s.Box({-HX, -HY + .04, FLOOR - .04}, {HX, HY - .04, FLOOR + .05}, Black, .015);
	s.Box({-HX + .1, -HY + .14, FLOOR}, {HX - .1, HY - .14, EAVES + .1}, Night, .01); // The dark inside. Glass lies before it.
	const Paint sash = Made(Surface::Wood, 0x8A5A38, .5);
	for (double k : {-1.0, 1.0}) {
		auto box = [&](double x0, double x1, double z0, double z1, double in, double out, const Paint &p, double bevel = .012) { s.Box({x0, std::min(k * (HY - in), k * (HY + out)), z0}, {x1, std::max(k * (HY - in), k * (HY + out)), z1}, p, bevel); };
		constexpr double DOOR = 7.75, HALF = .46;
		/* Lower and upper band, broken by the doors. */
		for (int part = 0; part < 3; part++) {
			const double x0 = part == 0 ? -HX : part == 1 ? -DOOR + HALF : DOOR + HALF, x1 = part == 0 ? -DOOR - HALF : part == 1 ? DOOR - HALF : HX;
			box(x0, x1, FLOOR, WAIST, .08, 0, Livery);
			box(x0, x1, TOP, EAVES + .04, .08, 0, Cream);
			box(x0, x1, WAIST - .02, WAIST + .035, .06, .022, Lining, .006);
			box(x0, x1, FLOOR - .01, FLOOR + .06, .06, .018, Black, .006);
			if (part != 1) box(x0, x1, WAIST, TOP, .08, 0, Cream);
		}
		constexpr int WINDOWS_ALONG = 10;
		constexpr double A = -DOOR + HALF, WIDE = 2 * (DOOR - HALF) / WINDOWS_ALONG;
		for (int i = 0; i <= WINDOWS_ALONG; i++) box(std::max(A, A + i * WIDE - .14), std::min(-A, A + i * WIDE + .14), WAIST, TOP, .08, 0, Cream);
		for (int i = 0; i < WINDOWS_ALONG; i++) {
			const double x0 = A + i * WIDE + .14, x1 = A + (i + 1) * WIDE - .14, y = k * (HY - .055);
			if (k > 0) s.Quad({x1, y, WAIST}, {x0, y, WAIST}, {x0, y, TOP}, {x1, y, TOP}, Glass); else s.Quad({x0, y, WAIST}, {x1, y, WAIST}, {x1, y, TOP}, {x0, y, TOP}, Glass);
			for (double z : {WAIST + .035, TOP}) box(x0, x1, z - .035, z + .02, .07, -.012, sash, .008);
			for (double x : {x0, x1}) box(x - .03, x + .03, WAIST, TOP, .07, -.010, sash, .008);
			box(x0, x1, TOP - .29, TOP - .255, .065, -.016, sash, .006);
			/* Curtains that are tied to the sides. */
			for (double e : {0.0, 1.0}) for (int c = 0; c < 3; c++) { const double w = .05, x = e == 0 ? x0 + .045 + c * w : x1 - .045 - (c + 1) * w; box(x, x + w * .96, WAIST + .06 + c * .10, TOP - .30, .053, -.045 + .006 * (c % 2), Made(Surface::Cloth, 0xC2503F, .9), .006); }
			Lined(s, k, HY, x0 - .04, x1 + .04, FLOOR + .16, WAIST - .13);
		}
		for (double d : {-DOOR, DOOR}) {
			box(d - HALF + .012, d + HALF - .012, FLOOR + .01, WAIST + .02, .09, -.018, Livery.Times(.92));
			box(d - HALF + .012, d + HALF - .012, TOP, EAVES + .02, .09, -.018, Cream);
			for (double e : {-1.0, 1.0}) box(d + e * (HALF - .10) - .09, d + e * (HALF - .10) + .09, WAIST, TOP + .01, .09, -.018, Cream);
			const double y = k * (HY - .06), x0 = d - HALF + .15, x1 = d + HALF - .15;
			if (k > 0) s.Quad({x1, y, WAIST}, {x0, y, WAIST}, {x0, y, TOP}, {x1, y, TOP}, Glass); else s.Quad({x0, y, WAIST}, {x1, y, WAIST}, {x1, y, TOP}, {x0, y, TOP}, Glass);
			Lined(s, k, HY - .018, d - HALF + .12, d + HALF - .12, FLOOR + .16, WAIST - .13);
			s.Bar({d + .30, k * (HY - .02), 1.98}, {d + .30, k * (HY + .05), 1.98}, .018, .018, 8, Brass);
			s.Box({d + .20, std::min(k * (HY + .035), k * (HY + .055)), 1.965}, {d + .32, std::max(k * (HY + .035), k * (HY + .055)), 1.995}, Brass, .006);
			for (double e : {-1.0, 1.0}) { const double x = d + e * (HALF + .07); const V3 grip[] = {{x, k * HY, 1.62}, {x, k * (HY + .06), 1.66}, {x, k * (HY + .06), 2.55}, {x, k * HY, 2.59}}; s.Tube(grip, .014, .014, 7, Brass); }
			for (double z : {.55, .87}) s.Box({d - .42, k * 1.32 - .13, z}, {d + .42, k * 1.32 + .13, z + .035}, Oak, .01);
			for (double e : {-.36, .36}) s.Box({d + e - .015, k * 1.24 - .02, .55}, {d + e + .015, k * 1.24 + .02, 1.15}, Black, .005);
		}
		/* A plate with the class, and one with the place where the train goes. */
		box(-.7, .7, TOP + .04, TOP + .17, .02, .02, Oak, .008);
		for (double x : {-4.4, 4.4}) box(x - .14, x + .14, 1.52, 1.78, .02, .014, Brass, .006);
		/* Rods below. */
		const V3 rod[] = {{-4.2, k * 1.05, .98}, {-1.5, k * 1.05, .58}, {1.5, k * 1.05, .58}, {4.2, k * 1.05, .98}};
		for (int i = 0; i < 3; i++) s.Bar(rod[i], rod[i + 1], .025, .025, 8, Black);
		for (double x : {-1.5, 1.5}) s.Box({x - .04, k * 1.05 - .04, .56}, {x + .04, k * 1.05 + .04, 1.0}, Black, .01);
	}
	s.Box({-1.25, -.95, .50}, {.25, -.35, .98}, Black.Times(1.2), .03); // Batteries, and a tank for the brakes.
	{ const Placed along(s, AlongX(s.at.Moved({.2, .62, .76}))); s.Lathe({0, 0, 0}, {{0, 0}, {.18, .02}, {.22, .08}, {.22, 1.32}, {.18, 1.38}, {0, 1.40}}, 18, Black.Times(1.2)); }
	/* Ends, with a door to the next coach. */
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		std::vector<V3> o{{0, -HY + .01, FLOOR}, {0, HY - .01, FLOOR}, {0, HY - .01, EAVES}};
		for (int i = 1; i < 14; i++) { const double t = Pi * i / 14; o.push_back({0, (HY - .01) * std::cos(t), EAVES + .42 * std::pow(std::sin(t), .75)}); }
		o.push_back({0, -HY + .01, EAVES});
		{ const Placed end(s, s.at.Moved({HX, 0, 0})); s.Plate(o, -.05, .0, Livery); }
		for (double y : {-.95, .95}) { s.Box({HX - .01, y - .26, WAIST + .02}, {HX + .015, y + .26, TOP - .02}, sash, .01); s.Quad({HX + .017, y - .21, WAIST + .07}, {HX + .017, y + .21, WAIST + .07}, {HX + .017, y + .21, TOP - .07}, {HX + .017, y - .21, TOP - .07}, Glass); }
		for (double y : {-.50, .50}) s.Box({HX - .02, y - .07, FLOOR}, {HX + .26, y + .07, 3.12}, Night.Times(1.6), .02); // Folds between two coaches.
		s.Box({HX - .02, -.57, 3.0}, {HX + .26, .57, 3.16}, Night.Times(1.6), .02);
		s.Box({HX - .02, -.44, FLOOR}, {HX + .05, .44, 3.02}, sash, .012);
		s.Quad({HX + .053, -.24, WAIST}, {HX + .053, .24, WAIST}, {HX + .053, .24, 2.85}, {HX + .053, -.24, 2.85}, Glass);
		for (double y : {-1.05, 1.05}) HeadLamp(s, {HX + .10, y, 1.75}, 1);
	}
	/* Roof, with a raised part that lets in light and air. */
	Sheet(s, Arc(HY + .07, EAVES + .02, .46, 22), -HX - .10, HX + .10, .045, Roofing, Roofing.Times(.7));
	constexpr double LANTERN = 7.4, LOW = 3.60, HIGH = 3.86;
	for (double k : {-1.0, 1.0}) {
		s.Box({-LANTERN, k * .62 - .025, LOW - .12}, {LANTERN, k * .62 + .025, HIGH}, Cream, .008);
		for (int i = 0; i < 16; i++) { const double x = -LANTERN + .46 + i * (2 * LANTERN - .92) / 15; s.Box({x - .30, std::min(k * .63, k * .652), LOW + .07}, {x + .30, std::max(k * .63, k * .652), HIGH - .04}, i % 3 == 1 ? sash : Glass, .006); }
	}
	for (double x : {-LANTERN, LANTERN}) s.Box({x - .03, -.62, LOW - .12}, {x + .03, .62, HIGH + .02}, Cream, .01);
	Sheet(s, Arc(.72, HIGH, .13, 12), -LANTERN - .12, LANTERN + .12, .035, Roofing, Roofing.Times(.7));
	for (int i = 0; i < 5; i++) s.Lathe({-6 + i * 3.0, 0, HIGH + .11}, {{.10, 0}, {.10, .08}, {.17, .09}, {.15, .14}, {0, .17}}, 14, Roofing.Times(.75));
}

void CoalWagon(Shape &s)
{
	constexpr double END = 5.2, BEAM = 4.78, HX = 4.62, HY = 1.36, FLOOR = 1.50, TOP = 2.86;
	Under(s, BEAM, 2.9);
	Ends(s, END, BEAM, false);
	Random r(7010);
	const Paint inside = Made(Surface::Metal, 0x6A5A50, .85);
	s.Box({-HX, -HY, FLOOR - .09}, {HX, HY, FLOOR}, inside, .01);
	for (double k : {-1.0, 1.0}) {
		s.Box({-HX, k * (HY - .035) - .035, FLOOR - .09}, {HX, k * (HY - .035) + .035, TOP}, Livery, .012);
		s.Box({-HX + .06, std::min(k * (HY - .09), k * (HY - .07)), FLOOR}, {HX - .06, std::max(k * (HY - .09), k * (HY - .07)), TOP - .05}, inside, .004);
		s.Box({-HX - .03, k * (HY - .01) - .075, TOP - .03}, {HX + .03, k * (HY - .01) + .075, TOP + .06}, Livery.Times(.8), .02);
		for (int i = 0; i <= 8; i++) {
			const double x = -HX + .06 + i * (2 * HX - .12) / 8;
			s.Box({x - .045, std::min(k * (HY - .01), k * (HY + .085)), FLOOR - .20}, {x + .045, std::max(k * (HY - .01), k * (HY + .085)), TOP - .02}, Livery.Times(.88), .014);
			Rivets(s, {x + .085, k * HY, FLOOR + .05}, {x + .085, k * HY, TOP - .1}, {0, k, 0}, 10, Livery);
		}
		/* Slides that let the coal out, below. */
		s.Quad({-1.25, k * HY, FLOOR - .09}, {1.25, k * HY, FLOOR - .09}, {1.0, k * .55, .62}, {-1.0, k * .55, .62}, Livery.Times(.75));
		s.Quad({-1.25, k * HY, FLOOR - .091}, {-1.0, k * .55, .619}, {1.0, k * .55, .619}, {1.25, k * HY, FLOOR - .091}, Livery.Times(.75));
		s.Box({-.95, k * .55 - .05, .50}, {.95, k * .55 + .05, .66}, Black.Times(1.3), .015);
		{ const Placed wheel(s, AlongY(s.at.Moved({1.55, k * 1.34, 1.10}))); s.Lathe({0, 0, 0}, {{.17, -.018}, {.20, -.018}, {.20, .018}, {.17, .018}, {.17, -.018}}, 20, Signal); for (int i = 0; i < 4; i++) { const double t = i * Pi / 4; s.Bar({-.18 * std::cos(t), -.18 * std::sin(t), 0}, {.18 * std::cos(t), .18 * std::sin(t), 0}, .013, .013, 6, Signal, false); } }
		s.Bar({1.55, k * .55, 1.10}, {1.55, k * 1.34, 1.10}, .022, .022, 8, Black);
		/* Plate for its number, and a mark that says where the middle is. */
		s.Box({-HX + 1.42, std::min(k * (HY - .01), k * (HY + .016)), 1.98}, {-HX + 2.18, std::max(k * (HY - .01), k * (HY + .016)), 2.34}, Cream, .006);
	}
	for (double x : {-1.25, 1.25}) { const double k = x > 0 ? 1 : -1; const V3 a{x, -HY, FLOOR - .09}, b{x, HY, FLOOR - .09}, c{k, .55, .62}, d{k, -.55, .62}; if (k > 0) s.Quad(a, d, c, b, Livery.Times(.7)); else s.Quad(a, b, c, d, Livery.Times(.7)); }
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		s.Box({HX - .07, -HY + .03, FLOOR - .09}, {HX, HY - .03, TOP}, Livery, .012);
		s.Box({HX - .092, -HY + .1, FLOOR}, {HX - .068, HY - .1, TOP - .05}, inside, .004);
		s.Box({HX - .085, -HY - .05, TOP - .03}, {HX + .065, HY + .05, TOP + .058}, Livery.Times(.8), .02);
		for (double y : {-.75, 0.0, .75}) s.Box({HX - .01, y - .045, 1.22}, {HX + .085, y + .045, TOP - .02}, Livery.Times(.88), .014);
		for (double y : {.93, 1.25}) s.Bar({HX + .07, y, 1.3}, {HX + .07, y, TOP + .02}, .014, .014, 6, Black);
		for (int i = 0; i < 5; i++) s.Bar({HX + .07, .93, 1.42 + i * .30}, {HX + .07, 1.25, 1.42 + i * .30}, .014, .014, 6, Black);
		s.Box({BEAM - .06, -1.16, 1.24}, {BEAM + .02, -1.04, 1.40}, Black, .01);
	}
	/* A bit of dust that stays in the corners. */
	for (int i = 0; i < 90; i++) { const double x = r.Around(HX - .2), y = (r.Chance(.5) ? 1 : -1) * r.In(.9, 1.2), q = r.In(.02, .05); s.Blob({x, y, FLOOR + q * .3}, {q, q, q}, 5, Night.Times(1.5)); }
}

void GrainWagon(Shape &s)
{
	constexpr double END = 5.8, BEAM = 5.38, HX = 5.22, HY = 1.36, FLOOR = 1.48, TOP = 3.04;
	Under(s, BEAM, 3.5);
	Ends(s, END, BEAM, false);
	Random r(7020);
	const Paint wood = Made(Surface::Wood, 0xC48F5A, .75), inside = Made(Surface::Wood, 0x9A7048, .85);
	for (int i = 0; i < 26; i++) s.Box({-HX + i * 2 * HX / 26 + .004, -HY + .02, FLOOR - .08}, {-HX + (i + 1) * 2 * HX / 26 - .004, HY - .02, FLOOR}, Vary(inside, r, .1), .008);
	for (double k : {-1.0, 1.0}) {
		auto box = [&](double x0, double x1, double z0, double z1, double in, double out, const Paint &p, double bevel = .012) { s.Box({x0, std::min(k * (HY - in), k * (HY + out)), z0}, {x1, std::max(k * (HY - in), k * (HY + out)), z1}, p, bevel); };
		constexpr int ROWS = 7;
		for (int i = 0; i < ROWS; i++) {
			const double z0 = FLOOR + i * (TOP - FLOOR) / ROWS, z1 = FLOOR + (i + 1) * (TOP - FLOOR) / ROWS - .008;
			const Paint p = i == 3 || i == 4 ? Made(Surface::Wood, 0xFFFFFF, .55, true) : wood; // A band in the colour of the company.
			for (double e : {-1.0, 1.0}) box(e > 0 ? .75 : -HX, e > 0 ? HX : -.75, z0, z1, .075, 0, Vary(p, r, .07), .010);
			box(-.74, .74, z0, z1, .075, .012, Vary(p, r, .07), .010);
		}
		s.Box({-HX + .04, std::min(k * (HY - .10), k * (HY - .07)), FLOOR}, {HX - .04, std::max(k * (HY - .10), k * (HY - .07)), TOP - .03}, inside, .004);
		box(-HX - .02, HX + .02, TOP - .01, TOP + .07, .10, .05, Oak, .015);
		box(-HX - .02, HX + .02, FLOOR - .16, FLOOR + .01, .06, .04, Livery.Times(.85), .015);
		for (int i = 0; i < 10; i++) { const double x = i < 5 ? -HX + .06 + i * (HX - .86) / 4 : .80 + (i - 5) * (HX - .86) / 4; box(x - .055, x + .055, FLOOR - .16, TOP, .01, .075, Livery, .014); }
		for (double e : {-1.0, 1.0}) for (int i = 0; i < 4; i++) if (i % 3 == 0) { const double a = e * (.86 + i * (HX - .86) / 4), b = e * (.74 + (i + 1) * (HX - .86) / 4); s.Beam({a, k * (HY + .03), i == 0 ? TOP - .1 : FLOOR + .06}, {b, k * (HY + .03), i == 0 ? FLOOR + .06 : TOP - .1}, {0, 1, 0}, .05, .10, Livery, .01); }
		/* Door with iron straps, and a lock. */
		for (double z : {FLOOR + .22, TOP - .28}) box(-.72, .72, z - .04, z + .04, 0, .035, Iron, .006);
		box(-.10, .10, 2.20, 2.32, 0, .05, Iron, .01);
		s.Bar({0, k * (HY + .06), 2.12}, {0, k * (HY + .06), 2.42}, .016, .016, 8, Iron);
		box(1.35, 2.15, 1.60, 1.90, 0, .02, Cream, .006); // Plate for its number, and two ears of grain.
		for (double x : {-2.0, -1.72}) for (int i = 0; i < 6; i++) for (double e : {-1.0, 1.0}) { const V3 a{x, k * (HY + .02), 1.62 + i * .05}; s.Beam(a, a + V3{e * .055, 0, .07}, {0, 1, 0}, .02, .03, Brass, .006); }
	}
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		for (int i = 0; i < 8; i++) s.Box({HX - .08, -HY + .02, FLOOR + i * .218}, {HX, HY - .02, FLOOR + i * .218 + .21}, Vary(wood, r, .07), .01);
		s.Box({HX - .11, -HY + .08, FLOOR}, {HX - .078, HY - .08, TOP + .1}, inside, .004);
		s.Box({HX - .10, -HY, TOP + .17}, {HX + .04, HY, TOP + .25}, Oak, .015);
		for (double y : {-1.28, -.45, .45, 1.28}) s.Box({HX - .01, y - .055, 1.22}, {HX + .07, y + .055, TOP + .18}, Livery, .014);
		for (int i = 0; i < 6; i++) s.Bar({HX + .06, .55, 1.40 + i * .30}, {HX + .06, 1.18, 1.40 + i * .30}, .014, .014, 6, Black);
		s.Box({BEAM - .06, -1.16, 1.24}, {BEAM + .02, -1.04, 1.40}, Black, .01);
	}
	/* Hoops for a cover, and the cover itself, rolled up on the right side. */
	for (int i = 0; i < 7; i++) { std::vector<V3> hoop = Arc(HY - .03, TOP + .05, .62, 18); for (V3 &p : hoop) p.x = -HX + .25 + i * (2 * HX - .5) / 6; s.Tube(hoop, .02, .02, 7, Iron); }
	s.Bar({-HX + .1, 0, TOP + .67}, {HX - .1, 0, TOP + .67}, .025, .025, 8, Oak);
	{ const Placed along(s, AlongX(s.at.Moved({0, -HY + .005, TOP + .16}))); const Paint cloth = Made(Surface::Cloth, 0xE4D5B0, .9); for (int i = 0; i < 24; i++) { const double a = -HX + .12 + i * (2 * HX - .24) / 24, b = a + (2 * HX - .24) / 24, q = .115 + r.Around(.010); s.Lathe({0, 0, 0}, {{q - .02, a}, {q, a + .08}, {q, b - .08}, {q - .02, b}}, 14, Vary(cloth, r, .04)); } for (double x : {-HX + .12, HX - .12}) s.Lathe({0, 0, x}, {{x < 0 ? 0 : .095, 0}, {x < 0 ? .095 : 0, 0}}, 14, cloth.Times(.8)); }
	for (int i = 0; i < 6; i++) { const double x = -HX + .9 + i * (2 * HX - 1.8) / 5; std::vector<V3> rope; for (int j = 0; j <= 14; j++) { const double t = 2 * Pi * j / 14; rope.push_back({x, -HY + .005 + .130 * std::cos(t), TOP + .16 + .130 * std::sin(t)}); } s.Tube(rope, .014, .014, 6, Oak); }
}

} // namespace

void MakeTrain(Shape &s, int i)
{
	switch (i) {
		case piece::KESTREL: Kestrel(s); break;
		case piece::KESTREL_AXLE: Axle(s, .80, 14, .32, Livery); break;
		case piece::KESTREL_AXLE_SMALL: Axle(s, .48, 10, 0, Livery); break;
		case piece::KESTREL_COUPLING: Coupling(s); break;
		case piece::KESTREL_ROD: Rod(s); break;
		case piece::KESTREL_PISTON: Piston(s); break;
		case piece::KESTREL_COAL: { const Placed placed(s, s.at.Moved({-4.75, 0, 2.86})); Mound(s, .77, 1.29, .42, 420, .10, Stuff, false, 7030); break; }
		case piece::COACH: Coach(s); break;
		case piece::COAL_WAGON: CoalWagon(s); break;
		case piece::GRAIN_WAGON: GrainWagon(s); break;
		case piece::BOGIE: Bogie(s); break;
		case piece::BOGIE_AXLE: Axle(s, .46, 9, 0, Black.Times(1.3)); break;
		case piece::LOAD_LUMPS: Mound(s, 4.54, 1.27, .48, 2600, .12, Stuff, false, 7040); break;
		default: Mound(s, 5.12, 1.27, .36, 0, .1, Made(Surface::Plain, 0xFFFFFF, .9, true), true, 7050); break;
	}
}

} // namespace rv::art
