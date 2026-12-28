// Riverfold: parts that many trains share.
#include "rail_kit.h"
#include "hull.h"

namespace rv::art {

using namespace colour;
using namespace rail;

Frame AlongX(const Frame &g) { Frame f = g; f.x = g.y; f.y = g.z; f.z = g.x; return f; }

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

std::vector<V3> Arc(double half, double foot, double rise, int parts)
{
	std::vector<V3> out;
	for (int i = 0; i <= parts; i++) { const double t = Pi * i / parts; out.push_back({0, -half * std::cos(t), foot + rise * std::pow(std::sin(t), .75)}); }
	return out;
}

void Lined(Shape &s, double k, double y, double x0, double x1, double z0, double z1, const Paint &paint, double wide)
{
	const double a = std::min(k * (y - .01), k * (y + .006)), b = std::max(k * (y - .01), k * (y + .006));
	for (double z : {z0, z1}) s.Box({x0, a, z - wide / 2}, {x1, b, z + wide / 2}, paint, .002);
	for (double x : {x0, x1}) s.Box({x - wide / 2, a, z0}, {x + wide / 2, b, z1}, paint, .002);
}

void Rivets(Shape &s, V3 a, V3 b, V3 out, int count, const Paint &paint)
{
	for (int i = 0; i < count; i++) { const V3 p = Mix(a, b, (i + .5) / count); s.Bar(p, p + out * .012, .014, .008, 6, paint); }
}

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

void HeadLamp(Shape &s, V3 at, double k)
{
	const Placed placed(s, k > 0 ? s.at.Moved(at) : s.at.Moved(at).Turned(Pi));
	s.Box({-.11, -.10, -.13}, {.07, .10, .12}, Pale, .02);
	s.Bar({.06, 0, 0}, {.11, 0, 0}, .092, .098, 18, Brass);
	s.Bar({.10, 0, 0}, {.118, 0, 0}, .078, .06, 18, Light);
	s.Lathe({-.02, 0, .115}, {{.07, 0}, {.06, .05}, {.08, .055}, {.03, .09}, {0, .10}}, 12, Brass);
	const V3 grip[] = {{-.02, -.08, .12}, {-.02, -.07, .22}, {-.02, 0, .26}, {-.02, .07, .22}, {-.02, .08, .12}};
	s.Tube(grip, .009, .009, 6, Black);
}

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

void Under(Shape &s, double beam, double pivot)
{
	for (double k : {-1.0, 1.0}) {
		s.Box({-beam + .1, k * 1.12 - .05, .96}, {beam - .1, k * 1.12 + .05, 1.20}, Black, .015);
		s.Box({-beam + .1, k * .32 - .05, .98}, {beam - .1, k * .32 + .05, 1.20}, Black, .012);
	}
	for (double x : {-pivot, pivot}) s.Box({x - .28, -1.12, .94}, {x + .28, 1.12, 1.16}, Black, .02);
}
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
		if (spokes == 0) ring({{0, -.030}, {radius * .55, -.030}, {in - .03, -.045}, {in - .03, .020}, {radius * .55, .035}, {0, .035}}, 32, paint); // A closed wheel.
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

void Coupling(Shape &s, double step)
{
	constexpr double Y0 = .915, Y1 = .985;
	for (double k : {-1.0, 1.0}) s.Box({k > 0 ? .06 : -step + .06, Y0 + .01, -.052}, {k > 0 ? step - .06 : -.06, Y1 - .01, .052}, Steel, .014);
	for (double x : {-step, 0.0, step}) { s.Bar({x, Y0, 0}, {x, Y1, 0}, .115, .115, 20, Steel); s.Bar({x, Y1 - .002, 0}, {x, Y1 + .012, 0}, .075, .07, 14, Brass); s.Bar({x, .95, .10}, {x, .95, .155}, .028, .022, 8, Brass); }
	for (double x : {-step / 2, step / 2}) for (double y : {Y0 + .006, Y1 - .006}) s.Box({x - .38 * step, y - .007, -.022}, {x + .38 * step, y + .007, .022}, Signal, .003);
}

void Rod(Shape &s, double length)
{
	s.Beam({.08, 0, 0}, {length - .06, 0, 0}, {0, 1, 0}, .055, .115, Steel, .014);
	s.Bar({0, -.055, 0}, {0, .055, 0}, .135, .135, 22, Steel);
	s.Box({-.16, -.045, -.11}, {.10, .045, .11}, Steel, .02);
	s.Bar({length, -.05, 0}, {length, .05, 0}, .095, .095, 16, Steel);
	for (double k : {-1.0, 1.0}) { s.Bar({0, k * .054, 0}, {0, k * .072, 0}, .075, .068, 14, Brass); s.Box({.34, k * .033 - .006, -.024}, {length - .3, k * .033 + .006, .024}, Signal, .003); }
	s.Bar({0, 0, .12}, {0, 0, .18}, .03, .022, 8, Brass);
}

void Piston(Shape &s, double reach)
{
	s.Box({-.15, -.055, -.135}, {.17, .055, .135}, Steel, .02);
	for (double z : {-.155, .155}) s.Box({-.19, -.07, z - .028}, {.21, .07, z + .028}, Black.Times(1.4), .012);
	for (double k : {-1.0, 1.0}) s.Bar({0, k * .05, 0}, {0, k * .085, 0}, .06, .055, 12, Brass);
	s.Bar({.15, 0, 0}, {reach, 0, 0}, .038, .038, 12, Steel);
}

void Cylinder(Shape &s, double k, double x, double length, double z, double bars, double top)
{
	{ const Placed along(s, AlongX(s.at.Moved({x, k * 1.20, z})));
		const double e = length;
		s.Lathe({0, 0, 0}, {{0, -.05}, {.09, -.05}, {.10, .0}, {.25, .0}, {.27, .04}, {.27, .10}, {.245, .12}, {.245, e - .19}, {.27, e - .17}, {.27, e - .11}, {.25, e - .07}, {.12, e - .06}, {.10, e - .01}, {0, e}}, 28, rail::Livery);
		for (double at : {.16, e - .23}) s.Lathe({0, 0, at}, {{.244, -.02}, {.254, -.02}, {.254, .02}, {.244, .02}}, 28, Brass);
		for (int i = 0; i < 10; i++) { const double t = 2 * Pi * i / 10; s.Bar({.19 * std::cos(t), .19 * std::sin(t), e - .08}, {.19 * std::cos(t), .19 * std::sin(t), e - .045}, .017, .015, 6, Steel); } }
	s.Box({x + .08, k * 1.08 - .25, z + .18}, {x + length - .15, k * 1.08 + .25, z + .56}, rail::Livery, .05);
	s.Box({x + .13, k * .75 - .15, z + .30}, {x + length - .24, k * .75 + .15, std::max(top - .06, z + .5)}, Black, .03);
	for (double u : {-.205, .205}) s.Box({bars, k * 1.20 - .045, z + u - .022}, {x + .04, k * 1.20 + .045, z + u + .022}, Steel, .008);
	s.Box({bars - .02, k * 1.20 - .06, z - .26}, {bars + .05, k * 1.20 + .06, top - .08}, Black, .01);
}

} // namespace rv::art
