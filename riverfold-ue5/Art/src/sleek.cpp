// Riverfold: smooth bodies and shared parts of monorail and maglev trains.
#include "sleek.h"

namespace rv::art::sleek {

Fuselage Smooth(double length, double low, double top, double half, double nose, double blunt, double droop, double square)
{
	Fuselage f{};
	f.length = length; f.wide = half; f.tall = (top - low) / 2; f.z = (top + low) / 2;
	f.nose = std::max(nose, .01); f.tail = .01; f.lift = 0; f.end = 1; f.blunt = blunt; f.droop = droop; f.square = square;
	f.from = -length / 2 + .20;
	if (nose <= 0) { f.cut = length / 2 - .20; f.closed = true; }
	return f;
}

void EndWall(Shape &s, const Fuselage &f, double x, bool door, const Paint &paint, double track)
{
	const double way = x > 0 ? 1 : -1;
	const V3 n{way, 0, 0};
	constexpr int N = 48;
	V3 m{x, 0, f.z};
	if (x < 0) for (int i = 0; i < N; i++) { const V3 p = f.P(x, 2 * Pi * i / N), q = f.P(x, 2 * Pi * (i + 1) / N); Facing(s, m, p, q, q, n, n, n, n, Black); }
	/* A rim and folds that meet those of the next coach. */
	for (int i = 0; i < N; i++) {
		auto at = [&](int j, double k, double out) { V3 p = f.P(x, 2 * Pi * j / N); return V3{x + way * out, p.y * k, f.z + (p.z - f.z) * k}; };
		auto side = [&](int j) { return f.Out(x, 2 * Pi * j / N); };
		Facing(s, at(i, .97, .0), at(i + 1, .97, .0), at(i + 1, .97, .12), at(i, .97, .12), side(i), side(i + 1), side(i + 1), side(i), paint);
		Facing(s, at(i, .97, .12), at(i + 1, .97, .12), at(i + 1, .90, .12), at(i, .90, .12), n, n, n, n, paint);
		Facing(s, at(i, .90, .12), at(i + 1, .90, .12), at(i + 1, .90, .0), at(i, .90, .0), -side(i), -side(i + 1), -side(i + 1), -side(i), Black);
	}
	auto box = [&](double x0, double x1, double y0, double y1, double z0, double z1, const Paint &p, double bevel) { s.Box({std::min(x + way * x0, x + way * x1), y0, z0}, {std::max(x + way * x0, x + way * x1), y1, z1}, p, bevel); };
	if (door) {
		for (double y : {-.56, .56}) box(-.02, .20, y - .07, y + .07, 1.16, 3.20, Night.Times(1.6), .02);
		box(-.02, .20, -.63, .63, 3.12, 3.28, Night.Times(1.6), .02);
		box(-.02, .05, -.49, .49, 1.16, 3.12, paint, .012); box(.04, .065, -.28, .28, 2.0, 2.92, Glass, .01);
	} else for (int i = 0; i < 5; i++) box(-.02, .05, -.9, .9, 1.5 + i * .3, 1.62 + i * .3, Grey, .02);
	if (track > 0) box(-.02, .03, -track, track, f.z - f.tall * .97, .85, Night, .004);
	box(0, .20, -.09, .09, .96, 1.12, Grey, .02);
}

void Strip(Shape &s, const Fuselage &f, double x0, double x1, double a0, double a1, double lift, const Paint &paint)
{
	const double straight = f.length / 2 - f.nose;
	for (double x = x0; x < x1 - 1e-6;) {
		double step = x < straight - .01 ? std::min(4.0, straight - x) : .30;
		if (x1 - x - step < .1) step = x1 - x;
		f.Patch(s, x, a0, x + step, a0, x + step, a1, x, a1, lift, paint);
		x += step;
	}
}
void Band(Shape &s, const Fuselage &f, double x0, double x1, double z0, double z1, double lift, const Paint &paint) { const double m = std::min(x0, f.length / 2 - f.nose - .02); Strip(s, f, x0, x1, f.AngleAt(m, z0), f.AngleAt(m, z1), lift, paint); }
void Sweep(Shape &s, const Fuselage &f, double x0, double x1, double z0, double z1, double z2, double z3, double lift, const Paint &paint)
{
	const double m = f.length / 2 - f.nose - .02, a0 = f.AngleAt(m, z0), a1 = f.AngleAt(m, z1), a2 = f.AngleAt(m, z2), a3 = f.AngleAt(m, z3);
	const int n = std::max(1, static_cast<int>((x1 - x0) / .4));
	for (int i = 0; i < n; i++) { auto a = [&](double p, double q, int j) { const double u = j / double(n), v = u * u * (3 - 2 * u); return p + (q - p) * v; }; const double xa = x0 + (x1 - x0) * i / n, xb = x0 + (x1 - x0) * (i + 1) / n; f.Patch(s, xa, a(a0, a2, i), xb, a(a0, a2, i + 1), xb, a(a1, a3, i + 1), xa, a(a1, a3, i), lift, paint); }
}
void Row(Shape &s, const Fuselage &f, double x0, double x1, double z0, double z1, double step, double half_wide, const Paint &band, const Paint &frame)
{
	const double m = std::min((x0 + x1) / 2, f.length / 2 - f.nose - .02), a0 = f.AngleAt(m, z0), a1 = f.AngleAt(m, z1), half = (a1 - a0) / 2 * f.tall - .07;
	Strip(s, f, x0, x1, a0, a1, .008, band);
	f.Windows(s, x0 + half_wide + .15, x1 - half_wide - .15, step, (a0 + a1) / 2, half_wide, half, frame);
}
void SideDoor(Shape &s, const Fuselage &f, double x, double low, double wide, double high, const Paint &paint)
{
	const double a0 = f.AngleAt(x, low), a1 = f.AngleAt(x, low + high), t = f.tall, d = .035;
	f.Patch(s, x - wide / 2 - d, a0 - d / t, x + wide / 2 + d, a0 - d / t, x + wide / 2 + d, a1 + d / t, x - wide / 2 - d, a1 + d / t, .014, Coal);
	for (double k : {-1.0, 1.0}) { const double p = x + k * .01, q = x + k * wide / 2, u = std::min(p, q), v = std::max(p, q); f.Patch(s, u, a0, v, a0, v, a1, u, a1, .022, paint); const double b0 = a0 + (a1 - a0) * .42, b1 = a0 + (a1 - a0) * .90; f.Patch(s, u + .09, b0, v - .09, b0, v - .09, b1, u + .09, b1, .030, Glass); }
	const double y = f.P(x, a0).y;
	for (double k : {-1.0, 1.0}) s.Box({x - wide / 2, std::min(k * (y - .10), k * (y + .03)), low - .10}, {x + wide / 2, std::max(k * (y - .10), k * (y + .03)), low - .05}, Silver, .01);
	const double l = f.AngleAt(x, low + high + .13);
	f.Patch(s, x - .20, l - .012, x + .20, l - .012, x + .20, l + .012, x - .20, l + .012, .016, Glow);
}
void NoseLamps(Shape &s, const Fuselage &f, double x, double a, double wide, double high)
{
	f.Patch(s, x, a - high, x - wide, a - high * .7, x - wide * 1.05, a + high * 1.4, x - wide * .05, a + high, .014, Coal);
	f.Patch(s, x - wide * .06, a, x - wide * .92, a + high * .22, x - wide * .92, a + high * 1.1, x - wide * .10, a + high * .8, .024, Light);
	f.Patch(s, x - wide * .06, a - high * .75, x - wide * .92, a - high * .45, x - wide * .92, a + high * .05, x - wide * .06, a - high * .18, .024, Red);
}
void Fence(Shape &s, const Fuselage &f, double x0, double x1, double z0, double z1, int count, const Paint &paint)
{
	const double a0 = f.AngleAt(x0, z0), a1 = f.AngleAt(x0, z1);
	f.Patch(s, x0, a0, x1, a0, x1, a1, x0, a1, .010, Coal);
	for (int i = 0; i < count; i++) { const double b0 = a0 + (a1 - a0) * (i + .25) / count, b1 = a0 + (a1 - a0) * (i + .75) / count; f.Patch(s, x0 + .05, b0, x1 - .05, b0, x1 - .05, b1, x0 + .05, b1, .022, paint); }
}
void Cooler(Shape &s, double x, double z, double hx, double hy, const Paint &paint)
{
	s.Box({x - hx, -hy, z - .10}, {x + hx, hy, z + .11}, paint, .06);
	for (double e : {-.5, .5}) { s.Lathe({x + e * hx, 0, z + .08}, {{.33, 0}, {.33, .06}, {.28, .07}, {.28, .04}, {0, .04}}, 24, Grey); for (int i = 0; i < 4; i++) { const double t = Pi * i / 4; s.Bar({x + e * hx - .28 * std::cos(t), -.28 * std::sin(t), z + .145}, {x + e * hx + .28 * std::cos(t), .28 * std::sin(t), z + .145}, .010, .010, 5, Silver, false); } }
}
void Coupler(Shape &s, double beam, double end)
{
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		s.Box({beam - .05, -.12, .96}, {end - .10, .12, 1.12}, Grey, .02); s.Box({end - .16, -.20, .92}, {end, .20, 1.16}, Coal, .03);
		for (double y : {-.55, .55}) s.Bar({beam - .02, y, 1.04}, {beam + .14, y, 1.04}, .10, .13, 14, Coal);
		const V3 hose[] = {{beam, .32, 1.0}, {beam + .12, .32, .98}, {beam + .18, .30, .86}, {end - .02, .24, .84}};
		s.Tube(hose, .03, .03, 7, Night);
	}
}
void Tails(Shape &s, double x, double y, double z) { for (double k : {1.0, -1.0}) { const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi)); for (double u : {-y, y}) { s.Box({x - .02, u - .13, z - .06}, {x + .02, u + .13, z + .06}, Coal, .015); s.Box({x + .01, u - .10, z - .035}, {x + .03, u + .10, z + .035}, Red, .008); } } }

void Sign(Shape &s, double k, V3 p, int kind, double q, const Paint &paint)
{
	const Placed placed(s, k > 0 ? s.at.Moved(p) : s.at.Moved(p).Turned(Pi)); // y points out of the side.
	switch (kind) {
		case 0: { std::vector<V3> horn{{-.95 * q, 0, .02 * q}, {-.6 * q, 0, .02 * q}, {-.3 * q, 0, 0}}; for (int i = 0; i <= 26; i++) { const double t = -Pi / 2 + 2 * Pi * i / 26; horn.push_back({.30 * q * std::cos(t), 0, .30 * q + .30 * q * std::sin(t)}); } horn.push_back({.3 * q, 0, .06 * q}); horn.push_back({.6 * q, 0, .19 * q}); s.Tube(horn, .045 * q, .045 * q, 8, paint);; { const V3 n{0, 1, 0}; Facing(s, {.55 * q, .02, .14 * q}, {.55 * q, .02, .25 * q}, {.92 * q, .02, .50 * q}, {.98 * q, .02, .08 * q}, n, n, n, n, paint); } break; }
		case 1: for (double e : {-.32, .32}) { s.Bar({e * q * .6, 0, -.9 * q}, {e * q * 1.5, 0, .75 * q}, .035 * q, .025 * q, 6, paint); for (int i = 0; i < 5; i++) for (double u : {-1.0, 1.0}) { const double t = .10 + i * .17; s.Blob({e * q * (.6 + .9 * (t + .45)) + u * .13 * q, 0, (t - .10) * q}, {.10 * q, .02, .13 * q}, 8, paint); } s.Blob({e * q * 1.6, 0, .90 * q}, {.09 * q, .02, .15 * q}, 8, paint); } break;
		case 2: { constexpr int N = 24; auto at = [&](int i) { const double t = 2 * Pi * i / N, r = .55 * q; return V3{r * std::sin(t) * (1 - .0 * t), .012, -.15 * q + (std::cos(t) > 0 ? std::pow(std::cos(t), 1.0) * 1.7 : std::cos(t)) * r}; }; for (int i = 0; i < N; i++) { const V3 a = at(i), b = at(i + 1), m{0, .012, -.15 * q}, out{0, 1, 0}; Facing(s, m, a, b, b, out, out, out, out, paint); } break; }
		case 3: s.Blob({0, 0, -.15 * q}, {.38 * q, .02, .30 * q}, 14, paint); for (int i = 0; i < 4; i++) { const double t = Pi * (.18 + i * .213); s.Blob({.58 * q * std::cos(t), 0, -.05 * q + .52 * q * std::sin(t)}, {.13 * q, .02, .17 * q}, 10, paint); } break;
		default: { constexpr int N = 20; for (int i = 0; i < N; i++) { auto out = [&](int j) { const double t = -2.2 + 4.4 * j / N; return V3{-q * .7 * std::cos(t), .012, q * .7 * std::sin(t)}; }; auto in = [&](int j) { const double u = -1 + 2.0 * j / N, t = u * 1.55; return V3{.41 * q - q * .62 * std::cos(t), .012, q * .57 * std::sin(t)}; }; const V3 n{0, 1, 0}; Facing(s, out(i), out(i + 1), in(i + 1), in(i), n, n, n, n, paint); } break; }
	}
}

} // namespace rv::art::sleek
