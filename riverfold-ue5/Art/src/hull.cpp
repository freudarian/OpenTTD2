// Riverfold: rounded bodies of road vehicles, and panes, bands and arches that follow their shape.
#include "rvart/safe.h"
#include "hull.h"
#include <algorithm>

namespace rv::art {

using namespace colour;
using namespace vehicle;

void Hull::Top(double rise, double inset, int steps, double ends)
{
	const Level l = this->levels.back();
	for (int i = 1; i <= steps; i++) {
		const double a = Pi / 2 * i / steps, in = inset * (1 - std::cos(a));
		this->levels.push_back({l.z + rise * std::sin(a), l.front - in * ends, l.back + in * ends, l.half - in, std::max(.04, l.round - in * .4)});
	}
}

Level Hull::At(double z) const
{
	const std::vector<Level> &v = this->levels;
	if (z <= v.front().z) return v.front();
	for (size_t i = 0; i + 1 < v.size(); i++) if (z <= v[i + 1].z) {
		const double t = (z - v[i].z) / std::max(1e-9, v[i + 1].z - v[i].z);
		auto mix = [t](double a, double b) { return a + (b - a) * t; };
		return {z, mix(v[i].front, v[i + 1].front), mix(v[i].back, v[i + 1].back), mix(v[i].half, v[i + 1].half), mix(v[i].round, v[i + 1].round)};
	}
	return v.back();
}

static V3 Place(const Level &l, double t, double k)
{
	const double r = std::min({l.round, l.half - .001, (l.front - l.back) / 2 - .001}), flat = l.half - r;
	double x, y;
	if (t < 1) { x = l.front; y = flat * t; }
	else if (t < 2) { const double a = (t - 1) * Pi / 2; x = l.front - r + r * std::cos(a); y = flat + r * std::sin(a); }
	else if (t < 3) { x = l.front - r - (l.front - l.back - 2 * r) * (t - 2); y = l.half; }
	else if (t < 4) { const double a = (t - 3) * Pi / 2; x = l.back + r - r * std::sin(a); y = flat + r * std::cos(a); }
	else { x = l.back; y = flat * (5 - t); }
	return {x, y * k, l.z};
}

V3 Hull::P(double t, double z, double k) const { return Place(this->At(z), t, k); }

/** Along the outline, from the front to the back over the left side. */
static V3 Along(double t)
{
	if (t < 1) return {0, 1, 0};
	if (t < 2) { const double a = (t - 1) * Pi / 2; return {-std::sin(a), std::cos(a), 0}; }
	if (t < 3) return {-1, 0, 0};
	if (t < 4) { const double a = (t - 3) * Pi / 2; return {-std::cos(a), -std::sin(a), 0}; }
	return {0, -1, 0};
}

static V3 Upright(const Level &a, const Level &b, double t, double k)
{
	const V3 way = Along(t), up = Place(b, t, 1) - Place(a, t, 1);
	const V3 n = Norm(Cross(way, up));
	return {n.x, n.y * k, n.z};
}

V3 Hull::Out(double t, double z, double k) const
{
	const std::vector<Level> &v = this->levels;
	for (size_t i = 0; i + 1 < v.size(); i++) if (z <= v[i + 1].z || i + 2 == v.size()) return Upright(v[i], v[i + 1], t, k);
	return {0, 0, 1};
}

double Hull::OnSide(double x, double z) const
{
	const Level l = this->At(z);
	const double r = std::min(l.round, l.half - .001), a = l.front - r, b = l.back + r;
	if (x > a) return 1 + std::acos(std::clamp((x - a) / r, 0.0, 1.0)) / (Pi / 2);
	if (x < b) return 3 + std::asin(std::clamp((b - x) / r, 0.0, 1.0)) / (Pi / 2);
	return 2 + (a - x) / (a - b);
}

double Hull::OnEnd(double u, double z, bool back) const
{
	const Level l = this->At(z);
	const double r = std::min(l.round, l.half - .001), flat = l.half - r, bend = r * Pi / 2, a = std::abs(u);
	const double t = a < flat ? a / flat : a < flat + bend ? 1 + (a - flat) / bend : 2 + (a - flat - bend) / (l.front - l.back - 2 * r);
	return back ? 5 - t : t;
}

void Facing(Shape &s, V3 a, V3 b, V3 c, V3 d, V3 na, V3 nb, V3 nc, V3 nd, const Paint &paint)
{
	auto tri = [&](V3 p, V3 q, V3 r, V3 np, V3 nq, V3 nr) {
		const V3 face = Cross(q - p, r - p);
		if (Len(face) < 1e-9) return;
		const bool front = Dot(face, np + nq + nr) > 0;
		const V3 flat = Norm(face) * (front ? 1.0 : -1.0);
		for (V3 *n : {&np, &nq, &nr}) if (Dot(*n, flat) < .05) *n = flat; // At a sharp fold the face counts, not the curve.
		if (front) s.Tri(p, q, r, np, nq, nr, paint); else s.Tri(p, r, q, np, nr, nq, paint);
	};
	tri(a, b, c, na, nb, nc);
	tri(a, c, d, na, nc, nd);
}

static const std::vector<double> &Steps()
{
	static const std::vector<double> all = [] {
		std::vector<double> t{0, 1};
		for (int i = 1; i <= 6; i++) t.push_back(1 + i / 6.0);
		for (int i = 1; i <= 8; i++) t.push_back(2 + i / 8.0);
		for (int i = 1; i <= 6; i++) t.push_back(3 + i / 6.0);
		t.push_back(5);
		return t;
	}();
	return all;
}

void Hull::Skin(Shape &s, const SafeFunction<Paint(double z)> &paint) const
{
	const std::vector<Level> &v = this->levels;
	const std::vector<double> &ts = Steps();
	const int n = static_cast<int>(v.size());
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i + 1 < n; i++) {
			const Paint p = paint((v[i].z + v[i + 1].z) / 2);
			/* Smooth where two parts bend a little, and a clear edge elsewhere. */
			auto normal = [&](int at, double t) {
				const V3 own = Upright(v[i], v[i + 1], t, k);
				const int o = at == i ? i - 1 : i + 1;
				if (o < 0 || o + 1 >= n) return own;
				const V3 other = Upright(v[o], v[o + 1], t, k);
				return Dot(own, other) > .82 ? Norm(own + other) : own;
			};
			for (size_t j = 0; j + 1 < ts.size(); j++) Facing(s, Place(v[i], ts[j], k), Place(v[i], ts[j + 1], k), Place(v[i + 1], ts[j + 1], k), Place(v[i + 1], ts[j], k), normal(i, ts[j]), normal(i, ts[j + 1]), normal(i + 1, ts[j + 1]), normal(i + 1, ts[j]), p);
		}
		/* Lids. */
		for (int end : {0, n - 1}) {
			const V3 up{0, 0, end == 0 ? -1.0 : 1.0};
			const Paint p = paint(end == 0 ? v[0].z : v[n - 1].z);
			for (size_t j = 0; j + 1 < ts.size(); j++) {
				const V3 a = Place(v[end], ts[j], k), b = Place(v[end], ts[j + 1], k);
				if (std::abs(a.x - b.x) > 1e-6) Facing(s, a, b, {b.x, 0, b.z}, {a.x, 0, a.z}, up, up, up, up, p);
			}
		}
	}
}

void Hull::Pane(Shape &s, const SafeFunction<double(double, double)> &t, const SafeFunction<double(double)> &side, double u0, double u1, double z0, double z1, double corner, double lift, const Paint &paint) const
{
	corner = std::min({corner, (u1 - u0) / 2.01, (z1 - z0) / 2.01});
	/* Columns: close together in the corners. */
	std::vector<double> us;
	if (corner > .004) for (int i = 0; i <= 5; i++) us.push_back(u0 + corner * (1 - std::cos(Pi / 2 * i / 5)));
	else us.push_back(u0);
	const double a = u0 + (corner > .004 ? corner : 0), b = u1 - (corner > .004 ? corner : 0);
	const int middle = std::max(1, static_cast<int>(std::ceil((b - a) / this->step)));
	for (int i = 1; i < middle; i++) us.push_back(a + (b - a) * i / middle);
	if (corner > .004) for (int i = 5; i >= 0; i--) us.push_back(u1 - corner * (1 - std::cos(Pi / 2 * i / 5)));
	else us.push_back(u1);
	/* The middle of an end is a border between left and right. */
	if (u0 < -1e-6 && u1 > 1e-6) { bool there = false; for (double u : us) there = there || std::abs(u) < 1e-9; if (!there) { us.push_back(0); std::sort(us.begin(), us.end()); } }
	auto cut = [&](double u) { const double d = std::min(u - u0, u1 - u); return corner < .004 || d >= corner ? 0 : corner - std::sqrt(std::max(0.0, corner * corner - (corner - d) * (corner - d))); };
	int bends = 0;
	for (const Level &l : this->levels) bends += l.z > z0 && l.z < z1;
	/* Where the body is curved, small steps keep it above the skin. */
	const int rows = std::max(1, static_cast<int>(std::ceil((z1 - z0) / (bends > 1 ? .03 : this->step * 1.17))));
	auto at = [&](double u, double v, double k, double out, V3 *n) { const double c = cut(u), z = z0 + c + (z1 - z0 - 2 * c) * v, where = t(u, z); *n = this->Out(where, z, k); return this->P(where, z, k) + *n * out; };

	for (size_t i = 0; i + 1 < us.size(); i++) {
		const double k = side((us[i] + us[i + 1]) / 2);
		for (int j = 0; j < rows; j++) {
			V3 n[4];
			const V3 p[] = {at(us[i], j / double(rows), k, lift, n), at(us[i + 1], j / double(rows), k, lift, n + 1), at(us[i + 1], (j + 1) / double(rows), k, lift, n + 2), at(us[i], (j + 1) / double(rows), k, lift, n + 3)};
			Facing(s, p[0], p[1], p[2], p[3], n[0], n[1], n[2], n[3], paint);
		}
		for (double v : {0.0, 1.0}) {
			V3 n0, n1;
			const V3 p = at(us[i], v, k, lift, &n0), q = at(us[i + 1], v, k, lift, &n1), pd = p - n0 * (lift + .012), qd = q - n1 * (lift + .012);
			V3 out = Norm(Cross(q - p, n0));
			if (Dot(out, V3{0, 0, v > .5 ? 1.0 : -1.0}) < 0) out = -out;
			Facing(s, p, q, qd, pd, out, out, out, out, paint);
		}
	}
	for (int end = 0; end < 2; end++) {
		const double u = end == 0 ? u0 : u1, k = side(end == 0 ? u0 + 1e-6 : u1 - 1e-6);
		for (int j = 0; j < rows; j++) {
			V3 n0, n1;
			const V3 p = at(u, j / double(rows), k, lift, &n0), q = at(u, (j + 1) / double(rows), k, lift, &n1), pd = p - n0 * (lift + .012), qd = q - n1 * (lift + .012);
			V3 out = Norm(Cross(q - p, n0));
			V3 inner; const V3 near = at(end == 0 ? u + .01 : u - .01, (j + .5) / rows, k, lift, &inner);
			if (Dot(out, p - near) < 0) out = -out;
			Facing(s, p, q, qd, pd, out, out, out, out, paint);
		}
	}
}

void Hull::Side(Shape &s, double k, double x0, double x1, double z0, double z1, double corner, double lift, const Paint &paint) const
{
	this->Pane(s, [this](double x, double z) { return this->OnSide(x, z); }, [k](double) { return k; }, x0, x1, z0, z1, corner, lift, paint);
}

void Hull::End(Shape &s, bool back, double u0, double u1, double z0, double z1, double corner, double lift, const Paint &paint) const
{
	this->Pane(s, [this, back](double u, double z) { return this->OnEnd(u, z, back); }, [](double u) { return u >= 0 ? 1.0 : -1.0; }, u0, u1, z0, z1, corner, lift, paint);
}

void Hull::Band(Shape &s, double z0, double z1, double lift, const Paint &paint) const
{
	const std::vector<double> &ts = Steps();
	for (double k : {1.0, -1.0}) for (size_t j = 0; j + 1 < ts.size(); j++) {
		V3 p[4], n[4];
		for (int i = 0; i < 4; i++) { const double t = ts[j + (i == 1 || i == 2)], z = i < 2 ? z0 : z1; n[i] = this->Out(t, z, k); p[i] = this->P(t, z, k) + n[i] * lift; }
		Facing(s, p[0], p[1], p[2], p[3], n[0], n[1], n[2], n[3], paint);
		const V3 up{0, 0, 1};
		Facing(s, p[3], p[2], p[2] - n[2] * (lift + .012), p[3] - n[3] * (lift + .012), up, up, up, up, paint);
		Facing(s, p[0], p[1], p[1] - n[1] * (lift + .012), p[0] - n[0] * (lift + .012), -up, -up, -up, -up, paint);
	}
}

void Hull::Arch(Shape &s, double k, double x, double wheel, double r, const Paint &lip) const
{
	static const Paint dark = Made(Surface::Plain, 0x14110F, .95);
	const double low = this->levels.front().z, a0 = std::asin(std::clamp((low - wheel) / r, -1.0, 1.0));
	constexpr int N = 16;
	auto at = [&](double q, double a, double lift) { const double px = x + q * std::cos(a), pz = std::max(low, wheel + q * std::sin(a)); const double t = this->OnSide(px, pz); return this->P(t, pz, k) + V3{0, k * lift, 0}; };
	const V3 out{0, k, 0};
	const V3 mid = this->P(this->OnSide(x, low), low, k) + V3{0, k * .006, 0};
	for (int i = 0; i < N; i++) {
		const double a = a0 + (Pi - 2 * a0) * i / N, b = a0 + (Pi - 2 * a0) * (i + 1) / N;
		const V3 p = at(r, a, .006), q = at(r, b, .006);
		if (Dot(Cross(p - mid, q - mid), out) > 0) s.Tri(mid, p, q, dark); else s.Tri(mid, q, p, dark);
		const V3 p1 = at(r, a, .07), q1 = at(r, b, .07), p2 = at(r + .05, a, .07), q2 = at(r + .05, b, .07), p3 = at(r + .05, a, -.01), q3 = at(r + .05, b, -.01);
		const V3 na{std::cos(a), 0, std::sin(a)}, nb{std::cos(b), 0, std::sin(b)};
		Facing(s, p1, q1, q2, p2, out, out, out, out, lip);
		Facing(s, p2, q2, q3, p3, na, nb, nb, na, lip);
		Facing(s, p, q, q1, p1, -na, -nb, -nb, -na, lip.Times(.6));
	}
}

void Hull::Window(Shape &s, double k, double x0, double x1, double z0, double z1, double corner, const Paint &frame) const
{
	this->Side(s, k, x0 - .035, x1 + .035, z0 - .035, z1 + .035, corner + .035, .014, frame);
	this->Side(s, k, x0, x1, z0, z1, corner, .020, colour::Glass);
}

void Hull::EndWindow(Shape &s, bool back, double u0, double u1, double z0, double z1, double corner, const Paint &frame) const
{
	this->End(s, back, u0 - .035, u1 + .035, z0 - .035, z1 + .035, corner + .035, .014, frame);
	this->End(s, back, u0, u1, z0, z1, corner, .020, colour::Glass);
}

Frame FaceForward(const Frame &g) { Frame f = g; f.x = g.y; f.y = g.z; f.z = g.x; return f; }

void Fender(Shape &s, V3 at, double r, double width, double a0, double a1, const Paint &paint)
{
	constexpr int N = 14, M = 6;
	auto place = [&](double a, int m, double in, V3 *n) {
		const double v = -1 + 2.0 * m / M, drop = .07 * v * v * v * v + in, y = width / 2 * v * (1 - in * .3);
		const V3 ray{std::cos(a), 0, std::sin(a)};
		*n = Norm(ray + V3{0, 1.1 * v * v * v, 0});
		return at + ray * (r + .07 - drop) + V3{0, y, 0};
	};
	for (int i = 0; i < N; i++) for (int m = 0; m < M; m++) for (double in : {0.0, .025}) {
		const double a = a0 + (a1 - a0) * i / N, b = a0 + (a1 - a0) * (i + 1) / N;
		V3 n[4];
		const V3 p[] = {place(a, m, in, n), place(b, m, in, n + 1), place(b, m + 1, in, n + 2), place(a, m + 1, in, n + 3)};
		if (in == 0) Facing(s, p[0], p[1], p[2], p[3], n[0], n[1], n[2], n[3], paint);
		else Facing(s, p[0], p[1], p[2], p[3], -n[0], -n[1], -n[2], -n[3], paint.Times(.4));
	}
	/* Its edges. */
	V3 n;
	for (int m : {0, M}) for (int i = 0; i < N; i++) { const double a = a0 + (a1 - a0) * i / N, b = a0 + (a1 - a0) * (i + 1) / N; const V3 out{0, m == 0 ? -1.0 : 1.0, 0}; Facing(s, place(a, m, 0, &n), place(b, m, 0, &n), place(b, m, .025, &n), place(a, m, .025, &n), out, out, out, out, paint); }
	for (double a : {a0, a1}) for (int m = 0; m < M; m++) { const V3 out = V3{-std::sin(a), 0, std::cos(a)} * (a == a0 ? -1 : 1); Facing(s, place(a, m, 0, &n), place(a, m + 1, 0, &n), place(a, m + 1, .025, &n), place(a, m, .025, &n), out, out, out, out, paint); }
}

void RoundLamp(Shape &s, V3 at, double r, double deep, const Paint &shell, const Paint &glass, bool back)
{
	const Placed placed(s, FaceForward(back ? s.at.Moved(at).Turned(Pi) : s.at.Moved(at)));
	s.Lathe({0, 0, -deep}, {{0, 0}, {r * .45, deep * .08}, {r * .85, deep * .45}, {r, deep * .85}, {r * 1.06, deep * .95}, {r * 1.02, deep * 1.05}, {r * .88, deep * 1.05}}, 20, shell);
	s.Lathe({0, 0, 0}, {{r * .90, .0}, {r * .6, r * .16}, {r * .25, r * .22}, {0, r * .23}}, 20, glass);
}

void PlateNumber(Shape &s, V3 at, bool back)
{
	const Placed placed(s, back ? s.at.Moved(at).Turned(Pi) : s.at.Moved(at));
	s.Box({-.01, -.24, -.055}, {.012, .24, .055}, back ? Made(Surface::Plain, 0xF5CB4A, .5) : colour::White, .006);
	const double w[] = {.05, .035, .05, .02, .05, .04};
	double y = .19;
	for (double k : w) { s.Box({.010, y - k, -.03}, {.016, y, .03}, colour::Iron, .002); y -= k + .024; }
}

Frame AlongY(const Frame &g) { Frame f = g; f.x = g.z; f.y = g.x; f.z = g.y; return f; }

void Doorway(Shape &s, const Hull &h, double k, double x, double wide, double low, double high)
{
	h.Side(s, k, x - wide / 2 - .05, x + wide / 2 + .05, low - .04, high + .06, .03, .024, Black);
	h.Side(s, k, x - wide / 2, x + wide / 2, low, high, .0, .028, Night);
	const double y = h.At(low).half;
	s.Box({x - wide / 2 + .02, std::min(k * (y - .1), k * (y + .035)), low - .05}, {x + wide / 2 - .02, std::max(k * (y - .1), k * (y + .035)), low + .02}, Silver, .006);
	for (int i = 1; i < 3; i++) h.Side(s, k, x - wide / 2 + .04, x + wide / 2 - .04, low + i * .17, low + i * .17 + .025, 0, .034, Silver);
	h.Side(s, k, x - .012, x + .012, low + .6, high - .3, 0, .034, Brass);
}

void Board(Shape &s, const Hull &h, bool back, double half, double z0, double z1, const Paint &ink, const Paint &frame)
{
	Paint letters = ink; letters.second = false; // They must be read.
	h.End(s, back, -half - .03, half + .03, z0 - .03, z1 + .03, .03, .024, frame);
	h.End(s, back, -half, half, z0, z1, .01, .030, Night);
	const double high = z1 - z0, a = z0 + high * .24, b = z1 - high * .24;
	double u = half * .86;
	const double w[] = {.11, .07, .09, .0, .08, .10, .05, .09, .07, .10};
	int i = 0;
	while (u > -half * .8 && i < 10) { const double wide = w[i] * high / .16; if (wide > 0) h.End(s, back, u - wide, u, a, i % 3 == 1 ? b - high * .12 : b, .0, .036, letters); u -= wide + .028 * high / .16 + (wide > 0 ? 0 : .06); i++; }
}

thread_local bool no_wipers = false;
void Wiper(Shape &s, const Hull &h, double u, double z, double lean, double high)
{
	if (no_wipers) return;
	const double z1 = z + high, u1 = u + lean;
	const V3 a = h.P(h.OnEnd(u, z, false), z, u >= 0 ? 1 : -1) + V3{.045, 0, 0}, b = h.P(h.OnEnd(u1, z1, false), z1, u1 >= 0 ? 1 : -1) + V3{.045, 0, 0};
	s.Bar(a, b, .010, .008, 6, Black); s.Bar(Mix(a, b, .35) - V3{.015, 0, 0}, b + (b - a) * .25 - V3{.015, 0, 0}, .012, .010, 6, Rubber);
	s.Bar(a - V3{.05, 0, 0}, a + V3{.01, 0, 0}, .02, .02, 8, Black);
}

void Mirror(Shape &s, V3 at, double k, double size)
{
	/* `at` is on the body, and the arm goes forward and out. */
	const V3 arm[] = {at, at + V3{.10, k * .12, .08}, at + V3{.22, k * .20, .04}, at + V3{.25, k * .22, -.10}};
	s.Tube(arm, .016, .014, 8, Black);
	s.Box(at + V3{.20, std::min(k * .13, k * .33), -.10 - size}, at + V3{.27, std::max(k * .13, k * .33), -.08}, Black, .03);
	s.Box(at + V3{.192, std::min(k * .15, k * .31), -.08 - size}, at + V3{.202, std::max(k * .15, k * .31), -.10}, Chrome, .002);
}

void Person(Shape &s, V3 at, const Paint &coat, const Paint &hat, bool cap)
{
	const Placed placed(s, s.at.Moved(at));
	const Paint skin = Made(Surface::Plain, 0xE8B48C, .7), trousers = Made(Surface::Cloth, 0x4B4A55, .9);
	for (double k : {-1.0, 1.0}) { s.Bar({.0, k * .09, .07}, {.36, k * .10, .10}, .085, .065, 10, trousers); s.Bar({.36, k * .10, .09}, {.40, k * .10, -.28}, .06, .05, 10, trousers); s.Blob({.44, k * .10, -.31}, {.11, .05, .045}, 10, Black); }
	s.Lathe({0, 0, .02}, {{.13, 0}, {.17, .10}, {.17, .30}, {.18, .42}, {.10, .53}, {.05, .55}}, 16, coat);
	for (double k : {-1.0, 1.0}) { const V3 arm[] = {{0, k * .17, .46}, {.06, k * .22, .30}, {.22, k * .19, .24}, {.36, k * .13, .30}}; s.Tube(arm, .05, .04, 10, coat); s.Blob({.38, k * .12, .31}, {.045, .04, .045}, 8, skin); }
	s.Bar({0, 0, .54}, {.01, 0, .62}, .05, .05, 10, skin);
	s.Blob({.02, 0, .71}, {.105, .10, .125}, 16, skin);
	s.Blob({.125, 0, .70}, {.03, .02, .02}, 8, skin);
	if (cap) { s.Lathe({.01, 0, .76}, {{.11, 0}, {.115, .03}, {.14, .07}, {.12, .10}, {0, .11}}, 16, hat); s.Box({.08, -.07, .755}, {.19, .07, .775}, Black, .006); }
	else s.Lathe({.01, 0, .77}, {{.17, 0}, {.17, .015}, {.105, .02}, {.10, .11}, {0, .12}}, 18, hat);
}

thread_local std::vector<Frame> *open_seats = nullptr;
void OpenSeat(const Shape &s, V3 at, double way) { if (open_seats) open_seats->push_back(way > 0 ? s.at.Moved(at) : s.at.Moved(at).Turned(Pi)); }

void Bench(Shape &s, V3 at, double half, double way)
{
	s.Box(at + V3{-.21, -half, .36}, at + V3{.21, half, .43}, Floor, .015);
	for (int i = 0; i < 3; i++) s.Box(at + V3{-way * .22 - .015, -half, .54 + i * .13}, at + V3{-way * .22 + .015, half, .63 + i * .13}, Floor, .008);
	for (double k : {-1.0, 1.0}) { s.Box(at + V3{-way * .22 - .03, k * (half - .06) - .02, 0}, at + V3{-way * .22 + .02, k * (half - .06) + .02, .90}, Black, .006); s.Box(at + V3{way * .15 - .02, k * (half - .06) - .02, 0}, at + V3{way * .15 + .02, k * (half - .06) + .02, .37}, Black, .006); }
}

/* ---- Paint on the sides. ---- */

Painting PaintingOn(const Hull &h, double step)
{
	Painting p;
	p.step = step;
	p.on = [&h](double x, double z, double k, V3 *out) { const double t = h.OnSide(x, z); *out = h.Out(t, z, k); return h.P(t, z, k); };
	return p;
}
void Painting::Tri(Shape &s, double k, V3 a, V3 b, V3 c, const Paint &paint, int deep) const
{
	const double ab = Len(b - a), bc = Len(c - b), ca = Len(a - c), most = std::max({ab, bc, ca});
	if (most > this->step && deep < 9) {
		/* Always the longest side: neighbours then share their corners. */
		if (ab >= most) { const V3 m = (a + b) * .5; this->Tri(s, k, a, m, c, paint, deep + 1); this->Tri(s, k, m, b, c, paint, deep + 1); }
		else if (bc >= most) { const V3 m = (b + c) * .5; this->Tri(s, k, a, b, m, paint, deep + 1); this->Tri(s, k, a, m, c, paint, deep + 1); }
		else { const V3 m = (c + a) * .5; this->Tri(s, k, a, b, m, paint, deep + 1); this->Tri(s, k, m, b, c, paint, deep + 1); }
		return;
	}
	V3 n[3], p[3];
	const V3 in[3] = {a, b, c};
	for (int i = 0; i < 3; i++) { p[i] = this->on(in[i].x, in[i].y, k, n + i); p[i] = p[i] + n[i] * this->lift; }
	Facing(s, p[0], p[1], p[2], p[2], n[0], n[1], n[2], n[2], paint);
}
void Painting::Patch(Shape &s, V3 middle, std::span<const V3> corners, const Paint &paint) const
{
	for (double k : {1.0, -1.0}) for (size_t i = 0; i < corners.size(); i++) { V3 a = corners[i], b = corners[(i + 1) % corners.size()]; a.z = b.z = middle.z = 0; this->Tri(s, k, middle, a, b, paint); }
}
void Painting::Spot(Shape &s, V3 at, double rx, double rz, const Paint &paint, double lean, int sides) const
{
	std::vector<V3> round;
	const double c = std::cos(lean), q = std::sin(lean);
	for (int i = 0; i < sides; i++) { const double a = 2 * Pi * i / sides, x = rx * std::cos(a), z = rz * std::sin(a); round.push_back({at.x + x * c - z * q, at.y + x * q + z * c, 0}); }
	this->Patch(s, at, round, paint);
}
void Painting::Line(Shape &s, std::span<const V3> path, const Paint &paint) const
{
	std::vector<V3> up, down;
	for (size_t i = 0; i < path.size(); i++) {
		V3 way = path[std::min(i + 1, path.size() - 1)] - path[i > 0 ? i - 1 : 0]; way.z = 0; way = Norm(way);
		const V3 at{path[i].x, path[i].y, 0}, side{-way.y, way.x, 0};
		up.push_back(at + side * path[i].z); down.push_back(at - side * path[i].z);
	}
	for (double k : {1.0, -1.0}) for (size_t i = 0; i + 1 < path.size(); i++) { this->Tri(s, k, down[i], down[i + 1], up[i + 1], paint); this->Tri(s, k, down[i], up[i + 1], up[i], paint); }
}
void Painting::Bison(Shape &s, V3 at, double q, const Paint &paint) const
{
	const auto p = [&](double x, double z, double wide = 0) { return V3{at.x + x * q, at.y + z * q, wide * q}; };
	const V3 body[] = {p(-.44, .02), p(-.40, .13), p(-.22, .17), p(-.04, .22), p(.10, .31), p(.22, .31), p(.32, .24), p(.42, .16), p(.50, .06), p(.50, -.08), p(.43, -.19), p(.35, -.17), p(.27, -.13), p(.14, -.16), p(-.10, -.11), p(-.26, -.09), p(-.40, -.12), p(-.46, -.08)};
	this->Patch(s, p(.05, .05), body, paint);
	const V3 horn[] = {p(.36, .17, .028), p(.43, .22, .026), p(.49, .24, .018), p(.52, .31, .004)}, tail[] = {p(-.42, .10, .012), p(-.50, .05, .012), p(-.52, -.08, .020), p(-.52, -.13, .006)};
	this->Line(s, horn, paint); this->Line(s, tail, paint);
	for (double x : {-.40, -.29, .13, .23}) { const V3 leg[] = {p(x, -.07, .042), p(x - .015, -.22, .026), p(x, -.35, .026)}; this->Line(s, leg, paint); }
}
void Painting::Swift(Shape &s, V3 at, double q, double lean, const Paint &paint) const
{
	const double c = std::cos(lean), w = std::sin(lean);
	const auto p = [&](double x, double z, double wide = 0) { return V3{at.x + (x * c - z * w) * q, at.y + (x * w + z * c) * q, wide * q}; };
	/* Long wings like a sickle, and a forked tail. */
	const V3 body[] = {p(.34, .02, .004), p(.26, .01, .05), p(.12, 0, .075), p(-.08, -.02, .055), p(-.24, -.04, .028)}, up[] = {p(.14, .03, .07), p(.02, .22, .055), p(-.18, .38, .035), p(-.46, .47, .002)}, down[] = {p(.10, -.03, .06), p(-.04, -.16, .045), p(-.20, -.24, .028), p(-.42, -.28, .002)};
	this->Line(s, body, paint); this->Line(s, up, paint); this->Line(s, down, paint);
	for (double e : {1.0, -1.0}) { const V3 tail[] = {p(-.20, -.035, .024), p(-.34, -.05 + e * .04, .016), p(-.46, -.06 + e * .09, .002)}; this->Line(s, tail, paint); }
}
void Painting::Wagtail(Shape &s, V3 at, double q, const Paint &paint, const Paint &breast) const
{
	const auto p = [&](double x, double z, double wide = 0) { return V3{at.x + x * q, at.y + z * q, wide * q}; };
	const V3 tail[] = {p(-.10, .02, .045), p(-.30, .08, .034), p(-.52, .16, .026)}, bill[] = {p(.34, .22, .022), p(.44, .21, .003)};
	this->Line(s, tail, paint); this->Line(s, bill, paint);
	for (double x : {.02, .10}) { const V3 leg[] = {p(x, -.08, .012), p(x + .02, -.26, .010)}; const V3 foot[] = {p(x - .03, -.26, .010), p(x + .07, -.26, .008)}; this->Line(s, leg, paint); this->Line(s, foot, paint); }
	this->Spot(s, p(.06, .03), .21 * q, .125 * q, paint, .30); this->Spot(s, p(.27, .21), .088 * q, .080 * q, paint);
	Painting over = *this; over.lift += .006;
	over.Spot(s, p(.15, .02), .085 * q, .07 * q, breast, .5); over.Spot(s, p(.29, .225), .018 * q, .018 * q, breast, 0, 8);
}
void Painting::Stork(Shape &s, V3 at, double q, const Paint &paint, const Paint &bill, const Paint &cloth) const
{
	const auto p = [&](double x, double z, double wide = 0) { return V3{at.x + x * q, at.y + z * q, wide * q}; };
	const V3 neck[] = {p(.10, .02, .050), p(.24, .06, .026), p(.36, .10, .020)}, beak[] = {p(.39, .10, .018), p(.58, .06, .003)}, legs[] = {p(-.16, -.01, .016), p(-.36, -.02, .010), p(-.52, -.01, .012)};
	const V3 front[] = {p(.10, .03, .075), p(.02, .18, .070), p(-.12, .32, .055), p(-.24, .40, .010)}, behind[] = {p(.12, .03, .05), p(.12, .20, .050), p(.05, .34, .035), p(-.02, .42, .006)}, rope[] = {p(.52, .072, .005), p(.52, -.05, .005)};
	this->Line(s, legs, bill); this->Line(s, beak, bill); this->Line(s, rope, paint); this->Line(s, behind, paint); this->Line(s, front, paint); this->Line(s, neck, paint);
	this->Spot(s, p(0, 0), .19 * q, .070 * q, paint, .08); this->Spot(s, p(.38, .105), .036 * q, .032 * q, paint);
	const V3 sack[] = {p(.52, -.04), p(.47, -.09), p(.455, -.15), p(.48, -.20), p(.52, -.215), p(.56, -.20), p(.585, -.15), p(.57, -.09)}; this->Patch(s, p(.52, -.13), sack, cloth);
}

} // namespace rv::art
