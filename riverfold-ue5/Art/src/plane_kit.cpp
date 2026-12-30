// Riverfold: round bodies, wings and engines of aircraft.
#include "rvart/safe.h"
#include "plane_kit.h"

namespace rv::art {

using namespace air;

double Fuselage::Size(double x, double &shift) const
{
	double f = 1;
	shift = 0;
	const double t = (this->length / 2 - x) / this->nose, u = (x + this->length / 2) / this->tail;
	if (t < 1) { const double n = std::pow(std::max(0.0, 1 - std::pow(1 - std::max(0.0, t), 2)), this->blunt); shift -= (1 - n) * this->droop * this->tall; f = n; }
	if (u < 1) { const double n = this->end + (1 - this->end) * std::pow(std::sin(Pi / 2 * std::max(0.0, u)), .95); shift += (1 - n) * this->lift * this->tall; f = std::min(f, n); }
	return f;
}
V3 Fuselage::P(double x, double a) const
{
	double shift;
	const double f = this->Size(x, shift), full = this->square == 2 ? 1 : std::pow(std::pow(std::abs(std::cos(a)), this->square) + std::pow(std::abs(std::sin(a)), this->square), -1 / this->square), q = std::sin(a) * full, c = std::cos(a) * full;
	double up = 1;
	if (this->hump > 0 && q > 0) {
		/* It begins right behind the nose, and gets lower slowly behind. */
		const double in = std::clamp((this->hump1 - x) / 5.0, 0.0, 1.0), back = std::clamp((x - this->hump0) / 11.0, 0.0, 1.0);
		up += this->hump * (in * in * (3 - 2 * in)) * (back * back * (3 - 2 * back));
	}
	return {x, this->wide * f * c * (up > 1 ? 1 - .10 * (up - 1) * q : 1), this->z + shift + this->tall * f * q * up};
}
V3 Fuselage::Out(double x, double a) const
{
	const double d = .02, x0 = std::max(-this->length / 2 + .001, x - d), x1 = std::min(this->length / 2 - .001, x + d);
	const V3 along = this->P(x1, a) - this->P(x0, a), round = this->P(x, a + .01) - this->P(x, a - .01), n = Cross(round, along) * -1.0;
	const V3 v = Len(n) < 1e-12 ? V3{x > 0 ? 1.0 : -1.0, 0, 0} : Norm(n);
	return Dot(v, V3{0, std::cos(a), std::sin(a)}) < -1e-6 ? -v : v;
}

void Fuselage::Skin(Shape &s, std::initializer_list<double> lines, const SafeFunction<Paint(int, double)> &paint) const
{
	std::vector<double> xs, as{-Pi / 2};
	std::vector<int> parts;
	const double front = std::min(this->length / 2, this->cut);
	constexpr int N = 20;
	for (int i = 0; i <= N; i++) xs.push_back(-this->length / 2 + this->tail * i / N);
	const double a0 = -this->length / 2 + this->tail, a1 = this->length / 2 - this->nose;
	const int mid = std::max(1, static_cast<int>((std::min(a1, front) - a0) / (this->hump > 0 ? 1.0 : 2.5)));
	for (int i = 1; i <= mid; i++) xs.push_back(a0 + (std::min(a1, front) - a0) * i / mid);
	if (front > a1) for (int i = 1; i <= 24; i++) { const double x = a1 + this->nose * std::sin(Pi / 2 * i / 24); if (x < front - .02) xs.push_back(x); }
	const bool whole = this->cut > this->length / 2;
	xs.push_back(whole ? front - .004 : front - 1e-6);
	if (this->from > -this->length / 2) { std::erase_if(xs, [&](double x) { return x < this->from + .02; }); xs.insert(xs.begin(), this->from); }
	int part = 0;
	std::vector<double> cuts(lines); cuts.push_back(Pi / 2);
	for (double c : cuts) { const double from = as.back(); const int n = std::max(1, static_cast<int>(std::ceil((c - from) / (Pi / 22)))); for (int i = 1; i <= n; i++) { as.push_back(from + (c - from) * i / n); parts.push_back(part); } part++; }
	for (int side = 0; side < 2; side++) {
		auto at = [&](double a) { return side == 0 ? a : Pi - a; };
		for (size_t i = 0; i + 1 < xs.size(); i++) for (size_t j = 0; j + 1 < as.size(); j++) {
			if (this->hole && this->hole(parts[j], (xs[i] + xs[i + 1]) / 2)) continue;
			const double x0 = xs[i], x1 = xs[i + 1], b0 = at(as[j]), b1 = at(as[j + 1]);
			Facing(s, this->P(x0, b0), this->P(x1, b0), this->P(x1, b1), this->P(x0, b1), this->Out(x0, b0), this->Out(x1, b0), this->Out(x1, b1), this->Out(x0, b1), paint(parts[j], (x0 + x1) / 2));
		}
		/* The small end of the tail, and the tip of the nose. */
		for (double x : {-this->length / 2, whole ? front - .004 : front - 1e-6}) {
			if (x > 0 ? !whole && !this->closed : this->from > -this->length / 2) continue;
			const V3 m{x, 0, (this->P(x, Pi / 2).z + this->P(x, -Pi / 2).z) / 2}, n{x < 0 ? -1.0 : 1.0, 0, 0};
			for (size_t j = 0; j + 1 < as.size(); j++) { const V3 p = this->P(x, at(as[j])), q = this->P(x, at(as[j + 1])); Facing(s, p, q, m, m, n, n, n, n, x < 0 || !whole ? Black : paint(parts[j], x)); }
		}
	}
}

double Fuselage::AngleAt(double x, double height) const
{
	double low = -Pi / 2, high = Pi / 2;
	for (int i = 0; i < 40; i++) { const double m = (low + high) / 2; (this->P(x, m).z < height ? low : high) = m; }
	return (low + high) / 2;
}

void Fuselage::Patch(Shape &s, double xa, double aa, double xb, double ab, double xc, double ac, double xd, double ad, double lift, const Paint &paint, int sides) const
{
	constexpr int N = 6;
	for (int side = 0; side < 2; side++) {
		if ((sides > 0 && side == 1) || (sides < 0 && side == 0)) continue;
		auto on = [&](int i, int j, V3 *n) { const double u = i / double(N), v = j / double(N), x = (xa * (1 - u) + xb * u) * (1 - v) + (xd * (1 - u) + xc * u) * v; double a = (aa * (1 - u) + ab * u) * (1 - v) + (ad * (1 - u) + ac * u) * v; if (side) a = Pi - a; *n = this->Out(x, a); return this->P(x, a) + *n * lift; };
		for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) { V3 n[4]; const V3 p = on(i, j, n), q = on(i + 1, j, n + 1), r = on(i + 1, j + 1, n + 2), t = on(i, j + 1, n + 3); Facing(s, p, q, r, t, n[0], n[1], n[2], n[3], paint); }
	}
}

void Fuselage::Window(Shape &s, double x, double a, double w, double h, const Paint &frame, int sides) const
{
	const double turn = h / std::max(.1, this->tall * 1.0);
	for (int side = 0; side < 2; side++) {
		if ((sides > 0 && side == 1) || (sides < 0 && side == 0)) continue;
		for (int ring = 0; ring < 2; ring++) {
			constexpr int N = 24;
			const double g = ring == 0 ? 1.0 + .035 / std::min(w, h) : 1, lift = ring == 0 ? .012 : .020;
			auto on = [&](double c, double q, V3 *n) { double b = a + turn * g * q; const double px = x + w * g * c; if (side) b = Pi - b; *n = this->Out(px, b); return this->P(px, b) + *n * lift; };
			V3 nm; const V3 m = on(0, 0, &nm);
			for (int i = 0; i < N; i++) { auto edge = [&](int k, V3 *n) { const double t = 2 * Pi * k / N, c = std::cos(t), q = std::sin(t); return on(std::copysign(std::pow(std::abs(c), .6), c), std::copysign(std::pow(std::abs(q), .6), q), n); }; V3 n0, n1; const V3 p = edge(i, &n0), q = edge(i + 1, &n1); Facing(s, m, p, q, q, nm, n0, n1, n1, ring == 0 ? frame : colour::Glass); }
		}
	}
}
void Fuselage::Windows(Shape &s, double x0, double x1, double step, double a, double w, double h, const Paint &frame) const
{
	const int n = std::max(1, static_cast<int>((x1 - x0) / step) + 1);
	for (int i = 0; i < n; i++) this->Window(s, x0 + (x1 - x0 - (n - 1) * step) / 2 + i * step, a, w, h, frame);
}
void Fuselage::Door(Shape &s, double x, double low, double wide, double high, const Paint &paint, int sides) const
{
	const double a0 = this->AngleAt(x, low), a1 = this->AngleAt(x, low + high), x0 = x - wide / 2, x1 = x + wide / 2, d = .03;
	this->Patch(s, x0 - d, a0 - d / this->tall, x1 + d, a0 - d / this->tall, x1 + d, a1 + d / this->tall, x0 - d, a1 + d / this->tall, .012, Black, sides);
	this->Patch(s, x0, a0, x1, a0, x1, a1, x0, a1, .020, paint, sides);
	const double a = a0 + (a1 - a0) * .72;
	for (int side = 0; side < 2; side++) { if ((sides > 0 && side == 1) || (sides < 0 && side == 0)) continue; const double b = side ? Pi - a : a, c = side ? Pi - (a0 + (a1 - a0) * .5) : a0 + (a1 - a0) * .5; s.Blob(this->P(x, b) + this->Out(x, b) * .01, {.13, .03, .15}, 12, colour::Glass); s.Blob(this->P(x + wide * .33, c) + this->Out(x, c) * .03, {.05, .03, .03}, 8, Silver); }
}
void Fuselage::Cockpit(Shape &s, double x, double d, const Paint &frame) const
{
	/* `x` is the front of the panes in the middle, and `d` how long they are. */
	auto pane = [&](double x0, double x1, double x2, double x3, double a0, double a1, double a2, double a3) {
		this->Patch(s, x0, a0, x1, a1, x2, a2, x3, a3, .012, frame);
		const double m = (x0 + x1 + x2 + x3) / 4, b = (a0 + a1 + a2 + a3) / 4, k = .90;
		auto in = [&](double v, double c) { return c + (v - c) * k; };
		this->Patch(s, in(x0, m), in(a0, b), in(x1, m), in(a1, b), in(x2, m), in(a2, b), in(x3, m), in(a3, b), .024, colour::Glass);
	};
	pane(x, x - d, x - d * 1.06, x - d * .10, Pi / 2 - .03, Pi / 2 - .02, .98, .92);
	pane(x - d * .12, x - d * 1.08, x - d * 1.35, x - d * .42, .90, .96, .50, .44);
	pane(x - d * 1.14, x - d * 1.95, x - d * 1.95, x - d * 1.40, .93, .84, .56, .50);
}

void Wing(Shape &s, std::span<const Slice> all, V3 up, const Paint &top, const Paint &below, const Paint &front, const Paint &tip)
{
	/* The cut: round at the front, sharp at the back. The number says how far back, from 0 to 1. */
	static constexpr double U[] = {0, .012, .05, .12, .25, .42, .60, .74, .76, 1};
	constexpr int N = 9;
	auto high = [](double u) { return 2.969 * std::sqrt(u) - 1.26 * u - 3.516 * u * u + 2.843 * u * u * u - 1.015 * u * u * u * u; };
	const int n = static_cast<int>(all.size());
	auto at = [&](int i, int j, double k) { const Slice &c = all[i]; return c.at + V3{-U[j] * c.chord, 0, 0} + up * (k * high(U[j]) * c.thick / 2 * (k > 0 ? 1.15 : .85)); };
	for (double k : {1.0, -1.0}) for (int i = 0; i + 1 < n; i++) for (int j = 0; j < N; j++) {
		auto normal = [&](int a, int b) {
			const int b0 = std::max(0, b - 1), b1 = std::min(N, b + 1), a0 = a == 0 ? 0 : a - (a + 1 >= n ? 1 : 0), a1 = std::min(n - 1, a0 + 1);
			V3 v = Cross(at(a, b1, k) - at(a, b0, k), at(a1, b, k) - at(a0, b, k));
			if (Len(v) < 1e-12) return up * k;
			v = Norm(v);
			if (b == 0) return V3{1, 0, 0};
			return Dot(v, up) * k < 0 ? -v : v;
		};
		const Paint &p = j < 2 ? front : i + 2 >= n && n > 2 ? tip : j == 7 ? Black : k > 0 ? top : below;
		Facing(s, at(i, j, k), at(i + 1, j, k), at(i + 1, j + 1, k), at(i, j + 1, k), normal(i, j), normal(i + 1, j), normal(i + 1, j + 1), normal(i, j + 1), p);
	}
	/* Round end. */
	const V3 out = Norm(all[n - 1].at - all[n - 2].at);
	for (int j = 0; j < N; j++) for (double k : {1.0, -1.0}) {
		const V3 a = at(n - 1, j, k), b = at(n - 1, j + 1, k), ma = (at(n - 1, j, 1) + at(n - 1, j, -1)) * .5, mb = (at(n - 1, j + 1, 1) + at(n - 1, j + 1, -1)) * .5;
		const double r0 = Len(at(n - 1, j, 1) - at(n - 1, j, -1)) * .5, r1 = Len(at(n - 1, j + 1, 1) - at(n - 1, j + 1, -1)) * .5;
		const V3 side = Norm(Cross(up, V3{1, 0, 0}) * (Dot(Cross(up, V3{1, 0, 0}), out) > 0 ? 1.0 : -1.0));
		Facing(s, a, b, mb + side * r1, ma + side * r0, up * k, up * k, side, side, j < 2 ? front : tip);
	}
}
void BothWings(Shape &s, std::vector<Slice> v, const Paint &top, const Paint &below, const Paint &front, const Paint &tip)
{
	Wing(s, v, {0, 0, 1}, top, below, front, tip);
	for (Slice &c : v) c.at.y = -c.at.y;
	Wing(s, v, {0, 0, 1}, top, below, front, tip);
}

void Blade(Shape &s, double turn, double r0, double r1, double chord, double thick, double t0, double t1, const Paint &paint, const Paint &end)
{
	constexpr int N = 12, M = 10;
	const V3 d{0, std::cos(turn), std::sin(turn)}, side{0, -std::sin(turn), std::cos(turn)}, x{1, 0, 0};
	auto at = [&](int i, int j, V3 *n) {
		const double u = i / double(N), wide = u < .12 ? .45 + u * 4.6 : u > .8 ? std::sqrt(std::max(.02, 1 - std::pow((u - .8) / .205, 2))) : 1, t = t0 + (t1 - t0) * std::sqrt(u), a = 2 * Pi * j / M;
		const V3 c = side * std::cos(t) + x * std::sin(t), h = x * std::cos(t) - side * std::sin(t);
		const double w = chord * wide / 2, q = thick * (1 - .7 * u) / 2;
		*n = Norm(c * (std::cos(a) / w) + h * (std::sin(a) / q));
		return d * (r0 + (r1 - r0) * u) + c * (w * std::cos(a)) + h * (q * std::sin(a));
	};
	for (int j = 0; j < M; j++) {
		for (int i = 0; i < N; i++) { V3 n[4]; const V3 a = at(i, j, n), b = at(i + 1, j, n + 1), c = at(i + 1, j + 1, n + 2), e = at(i, j + 1, n + 3); Facing(s, a, b, c, e, n[0], n[1], n[2], n[3], i >= N - 2 ? end : paint); }
		V3 n0, n1; const V3 a = at(N, j, &n0), b = at(N, j + 1, &n1); Facing(s, a, b, d * r1, d * r1, d, d, d, d, end);
	}
}

void JetEngine(Shape &s, const Jet &j, const Paint &shell, const Paint &lip)
{
	const Placed p(s, FaceForward(s.at.Moved(j.at)));
	const double r = j.r, l = j.length;
	/* Shell from the back to the front, the lip, and the inside. */
	s.Lathe({0, 0, 0}, {{r * .74, -l * .80}, {r * .90, -l * .62}, {r * 1.02, -l * .38}, {r * 1.05, -l * .18}, {r * 1.02, -l * .05}}, 32, shell);
	s.Lathe({0, 0, 0}, {{r * 1.02, -l * .05}, {r * .99, -.02}, {r * .94, .02}, {r * .88, -.01}, {r * .85, -l * .06}}, 32, lip);
	s.Lathe({0, 0, 0}, {{r * .85, -l * .06}, {r * .86, -l * .13}}, 32, Belly);
	s.Lathe({0, 0, 0}, {{r * .86, -l * .13}, {0, -l * .13}}, 32, Dark);
	for (int i = 0; i < 18; i++) { const double a = 2 * Pi * i / 18; s.Beam({r * .22 * std::cos(a), r * .22 * std::sin(a), -l * .115}, {r * .84 * std::cos(a), r * .84 * std::sin(a), -l * .115}, Norm({-std::sin(a), std::cos(a), .9}), r * .17, r * .02, Silver, .002); }
	s.Lathe({0, 0, 0}, {{r * .24, -l * .115}, {r * .20, -l * .085}, {r * .10, -l * .062}, {0, -l * .055}}, 18, Livery);
	s.Lathe({0, 0, 0}, {{r * .66, -l * .78}, {r * .74, -l * .80}}, 32, Dark);
	s.Lathe({0, 0, 0}, {{0, -l * .79}, {r * .66, -l * .79}}, 32, Dark);
	s.Lathe({0, 0, 0}, {{r * .46, -l * .97}, {r * .56, -l * .88}, {r * .60, -l * .79}}, 28, Silver);
	s.Lathe({0, 0, 0}, {{0, -l * 1.08}, {r * .10, -l * 1.05}, {r * .28, -l * .95}, {r * .30, -l * .92}}, 20, Black);
	s.Lathe({0, 0, 0}, {{r * .30, -l * .94}, {r * .46, -l * .97}}, 28, Dark);
	s.Lathe({0, 0, 0}, {{r * 1.052, -l * .24}, {r * 1.062, -l * .235}, {r * 1.062, -l * .205}, {r * 1.052, -l * .20}}, 32, Livery);
}
void Pylon(Shape &s, const Jet &j, double top, double back, const Paint &paint)
{
	const double y = j.at.y, x = j.at.x, r = j.r, l = j.length;
	const Slice v[] = {{{x - l * .22, y, j.at.z + r * .85}, l * .85, r * .30}, {{x - back, y, top}, l * .95, r * .30}};
	Wing(s, v, {0, 1, 0}, paint, paint, paint, paint);
}

void Nacelle(Shape &s, V3 at, double r, double length, const Paint &shell, bool radial)
{
	const Placed p(s, FaceForward(s.at.Moved(at)));
	if (radial) {
		/* Cylinders in a ring, behind an open cowl. */
		s.Lathe({0, 0, 0}, {{r * .98, -r * 1.1}, {r * 1.06, -r * .7}, {r * 1.04, -r * .25}, {r * .92, -.02}, {r * .82, -.04}, {r * .84, -r * .3}}, 32, shell);
		s.Lathe({0, 0, 0}, {{r * .84, -r * .55}, {0, -r * .55}}, 28, Dark);
		for (int i = 0; i < 9; i++) { const double a = 2 * Pi * i / 9; const V3 d{std::cos(a), std::sin(a), 0}; s.Bar(d * (r * .3) + V3{0, 0, -r * .36}, d * (r * .82) + V3{0, 0, -r * .36}, r * .115, r * .10, 9, Black); for (int k = 0; k < 4; k++) s.Bar(d * (r * (.42 + k * .1)) + V3{0, 0, -r * .36}, d * (r * (.45 + k * .1)) + V3{0, 0, -r * .36}, r * .145, r * .145, 9, Silver); }
		s.Lathe({0, 0, 0}, {{r * .34, -r * .5}, {r * .34, -r * .16}, {r * .16, -r * .04}, {0, -r * .02}}, 18, Belly);
		s.Lathe({0, 0, 0}, {{r * .04, -length}, {r * .35, -length * .88}, {r * .70, -length * .62}, {r * .90, -length * .32}, {r * .96, -r * 1.05}}, 28, shell);
	} else s.Lathe({0, 0, 0}, {{r * .10, -length}, {r * .40, -length * .88}, {r * .78, -length * .62}, {r * .98, -length * .34}, {r, -length * .18}, {r * .88, -length * .06}, {r * .50, -.06}, {r * .44, 0}, {0, 0}}, 28, shell);
}

void Lamp(Shape &s, V3 at, double r, uint32_t rgb) { s.Blob(at, {r * 1.6, r, r}, 12, Made(Surface::Lamp, rgb, .3)); }
void Emblem(Shape &s, V3 at, double r, double thick)
{
	const Placed p(s, AlongY(s.at.Moved(at)));
	s.Lathe({0, 0, -thick}, {{0, 0}, {r, .0}, {r, thick * 2}, {0, thick * 2}}, 28, White);
	/* A small bird. */
	for (double k : {1.0, -1.0}) { const double z = k * (thick + .012); const V3 b[] = {{-r * .10, -r * .55, z}, {r * .16, -.0, z}, {r * .42, r * .62, z}, {-r * .02, r * .12, z}, {-r * .18, -r * .02, z}}; auto tri = [&](V3 a, V3 c, V3 d) { if (Cross(c - a, d - a).z * k > 0) s.Tri(a, c, d, Livery); else s.Tri(a, d, c, Livery); }; tri(b[0], b[1], b[4]); tri(b[1], b[2], b[3]); tri(b[1], b[3], b[4]); const V3 c[] = {{-r * .02, -r * .05, z + k * .004}, {r * .10, -r * .25, z + k * .004}, {-r * .50, -r * .62, z + k * .004}}; tri(c[0], c[1], c[2]); }
}

} // namespace rv::art
