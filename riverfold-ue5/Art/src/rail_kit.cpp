// Riverfold: parts that many trains share.
#include "rail_kit.h"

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

} // namespace rv::art
