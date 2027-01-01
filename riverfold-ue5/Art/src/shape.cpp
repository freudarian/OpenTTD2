#include "rvart/shape.h"
#include <algorithm>

namespace rv::art {

static double Linear(uint32_t byte)
{
	const double c = byte / 255.0;
	return c <= .04045 ? c / 12.92 : std::pow((c + .055) / 1.055, 2.4);
}

V3 Rgb(uint32_t hex) { return {Linear(hex >> 16 & 255), Linear(hex >> 8 & 255), Linear(hex & 255)}; }

V3 BothPaints(V3 a, V3 b)
{
	const auto both = [](double one, double two) { return std::clamp(one, 0.0, 1.0) + .25 + 2 * (1 + std::round(255 * std::sqrt(std::clamp(two, 0.0, 1.0)))); };
	return {both(a.x, b.x), both(a.y, b.y), both(a.z, b.z)};
}
V3 FirstOf(V3 t) { const auto one = [](double v) { return v < 2 ? v : v - 2 * std::floor(v / 2) - .25; }; return {one(t.x), one(t.y), one(t.z)}; }
V3 SecondOf(V3 t) { const auto two = [](double v) { const double k = (std::floor(v / 2) - 1) / 255; return v < 2 ? 1 : k * k; }; return {two(t.x), two(t.y), two(t.z)}; }

Paint Made(Surface surface, uint32_t hex, double rough, bool tinted) { return {Rgb(hex), rough, surface, tinted}; }

Frame Frame::Turned(double a) const
{
	Frame f = *this;
	f.x = this->x * std::cos(a) + this->y * std::sin(a);
	f.y = this->y * std::cos(a) - this->x * std::sin(a);
	return f;
}

Frame Frame::Tipped(double a) const
{
	Frame f = *this;
	f.x = this->x * std::cos(a) - this->z * std::sin(a);
	f.z = this->z * std::cos(a) + this->x * std::sin(a);
	return f;
}

Frame Frame::Rolled(double a) const
{
	Frame f = *this;
	f.y = this->y * std::cos(a) + this->z * std::sin(a);
	f.z = this->z * std::cos(a) - this->y * std::sin(a);
	return f;
}

void Shape::Tri(V3 a, V3 b, V3 c, V3 na, V3 nb, V3 nc, const Paint &paint)
{
	const V3 p[] = {a, b, c}, n[] = {na, nb, nc};
	Triangle t;
	t.paint = paint;
	for (int i = 0; i < 3; i++) {
		t.p[i] = this->at.At(p[i]);
		t.n[i] = this->at.Way(n[i]);
		if (this->warp) t.p[i] = this->warp(t.p[i]);
	}
	const V3 area = Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]);
	if (Len(area) > 1e-9) this->triangles.push_back(t);
}

void Shape::Tri(V3 a, V3 b, V3 c, const Paint &paint)
{
	const V3 n = Norm(Cross(b - a, c - a));
	this->Tri(a, b, c, n, n, n, paint);
}

void Shape::Quad(V3 a, V3 b, V3 c, V3 d, const Paint &paint)
{
	const V3 n = Norm(Cross(c - a, d - b));
	this->Tri(a, b, c, n, n, n, paint);
	this->Tri(a, c, d, n, n, n, paint);
}

void Shape::Quad(const V3 (&p)[4], const V3 (&n)[4], const Paint &paint)
{
	this->Tri(p[0], p[1], p[2], n[0], n[1], n[2], paint);
	this->Tri(p[0], p[2], p[3], n[0], n[2], n[3], paint);
}

void Shape::Box(V3 lo, V3 hi, const Paint &paint, double bevel)
{
	const V3 mid = (lo + hi) * .5, half = (hi - lo) * .5;
	const double b = std::min({bevel, half.x * .45, half.y * .45, half.z * .45});
	const V3 axes[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
	const double h[] = {half.x, half.y, half.z};
	/* The place on side `i` of the box near a corner given by its signs. */
	auto corner = [&](int i, const double (&s)[3]) {
		V3 p = mid;
		for (int k = 0; k < 3; k++) p = p + axes[k] * (s[k] * (k == i ? h[k] : h[k] - b));
		return p;
	};
	for (int i = 0; i < 3; i++) {
		const int j = (i + 1) % 3, k = (i + 2) % 3;
		for (double s : {-1.0, 1.0}) {
			auto side = [&](double u, double v) { double q[3]; q[i] = s; q[j] = u * s; q[k] = v; return corner(i, {q[0], q[1], q[2]}); };
			const V3 n = axes[i] * s;
			this->Quad({side(-1, -1), side(1, -1), side(1, 1), side(-1, 1)}, {n, n, n, n}, paint);
			/* Edge between this side and the next one. */
			for (double t : {-1.0, 1.0}) {
				double q0[3], q1[3];
				q0[i] = q1[i] = s; q0[j] = q1[j] = t; q0[k] = -1; q1[k] = 1;
				V3 a = corner(i, q0), c = corner(j, q0), d = corner(j, q1), e = corner(i, q1);
				const V3 m = axes[j] * t;
				if (s * t > 0) this->Quad({a, c, d, e}, {n, m, m, n}, paint); else this->Quad({c, a, e, d}, {m, n, n, m}, paint);
			}
		}
	}
	for (double sx : {-1.0, 1.0}) for (double sy : {-1.0, 1.0}) for (double sz : {-1.0, 1.0}) {
		const double s[] = {sx, sy, sz};
		const V3 a = corner(0, s), c = corner(1, s), d = corner(2, s), n[] = {axes[0] * sx, axes[1] * sy, axes[2] * sz};
		if (sx * sy * sz > 0) this->Tri(a, c, d, n[0], n[1], n[2], paint); else this->Tri(a, d, c, n[0], n[2], n[1], paint);
	}
}

void Shape::Beam(V3 a, V3 b, V3 side, double width, double height, const Paint &paint, double bevel)
{
	const Frame before = this->at;
	Frame f;
	f.o = this->at.At(a);
	f.x = this->at.Way(Norm(b - a));
	f.y = Norm(this->at.Way(side) - f.x * Dot(this->at.Way(side), f.x));
	f.z = Cross(f.x, f.y);
	this->at = f;
	this->Box({0, -width / 2, -height / 2}, {Len(b - a), width / 2, height / 2}, paint, bevel);
	this->at = before;
}

void Shape::Bar(V3 a, V3 b, double r0, double r1, int sides, const Paint &paint, bool caps)
{
	const V3 d = Norm(b - a), u = Norm(Cross(std::abs(d.z) < .9 ? V3{0, 0, 1} : V3{1, 0, 0}, d)), v = Cross(d, u);
	auto way = [&](int i) { const double t = 2 * Pi * i / sides; return u * std::cos(t) + v * std::sin(t); };
	for (int i = 0; i < sides; i++) {
		const V3 p = way(i), q = way(i + 1);
		this->Quad({a + p * r0, a + q * r0, b + q * r1, b + p * r1}, {p, q, q, p}, paint);
		if (!caps) continue;
		this->Tri(b, b + p * r1, b + q * r1, d, d, d, paint);
		this->Tri(a, a + q * r0, a + p * r0, -d, -d, -d, paint);
	}
}

void Shape::Tube(std::span<const V3> p, double r0, double r1, int sides, const Paint &paint)
{
	const size_t n = p.size();
	std::vector<V3> ring(n * sides), out(n * sides);
	V3 u{0, 0, 1};
	for (size_t i = 0; i < n; i++) {
		const V3 d = Norm(p[std::min(i + 1, n - 1)] - p[i == 0 ? 0 : i - 1]);
		u = u - d * Dot(u, d);
		if (Len(u) < .1) u = Cross(d, std::abs(d.x) < .8 ? V3{1, 0, 0} : V3{0, 1, 0});
		u = Norm(u); // Carried on from ring to ring, so that the tube does not twist.
		const V3 v = Cross(d, u);
		const double r = r0 + (r1 - r0) * static_cast<double>(i) / static_cast<double>(n - 1);
		for (int k = 0; k < sides; k++) {
			const double t = 2 * Pi * k / sides;
			out[i * sides + k] = u * std::cos(t) + v * std::sin(t);
			ring[i * sides + k] = p[i] + out[i * sides + k] * r;
		}
	}
	for (size_t i = 0; i + 1 < n; i++) for (int k = 0; k < sides; k++) {
		const size_t a = i * sides + k, b = i * sides + (k + 1) % sides, c = b + sides, d = a + sides;
		this->Quad({ring[a], ring[b], ring[c], ring[d]}, {out[a], out[b], out[c], out[d]}, paint);
	}
	for (int k = 1; k + 1 < sides; k++) {
		this->Tri(ring[0], ring[k + 1], ring[k], paint);
		const size_t e = (n - 1) * sides;
		this->Tri(ring[e], ring[e + k], ring[e + k + 1], paint);
	}
}

void Shape::Lathe(V3 foot, std::initializer_list<Ring> rings, int sides, const Paint &paint)
{
	for (const Ring *q = rings.begin(); q + 1 != rings.end(); q++) {
		const V3 slope = Norm({q[1].z - q[0].z, 0, q[0].r - q[1].r});
		for (int i = 0; i < sides; i++) {
			auto at = [&](int k, double r, double z) { const double t = 2 * Pi * k / sides; return V3{r * std::cos(t), r * std::sin(t), z}; };
			const V3 a = at(i, slope.x, slope.z), b = at(i + 1, slope.x, slope.z);
			this->Quad({foot + at(i, q[0].r, q[0].z), foot + at(i + 1, q[0].r, q[0].z), foot + at(i + 1, q[1].r, q[1].z), foot + at(i, q[1].r, q[1].z)}, {a, b, b, a}, paint);
		}
	}
}

void Shape::Blob(V3 c, V3 r, int sides, const Paint &paint)
{
	const int rows = std::max(2, sides / 2);
	auto way = [&](int row, int i) { const double a = Pi * row / rows - Pi / 2, t = 2 * Pi * i / sides; return V3{std::cos(a) * std::cos(t), std::cos(a) * std::sin(t), std::sin(a)}; };
	auto at = [&](V3 d) { return c + V3{d.x * r.x, d.y * r.y, d.z * r.z}; };
	auto out = [&](V3 d) { return Norm({d.x / r.x, d.y / r.y, d.z / r.z}); };
	for (int row = 0; row < rows; row++) for (int i = 0; i < sides; i++) {
		const V3 p = way(row, i), q = way(row, i + 1), s = way(row + 1, i + 1), t = way(row + 1, i);
		this->Quad({at(p), at(q), at(s), at(t)}, {out(p), out(q), out(s), out(t)}, paint);
	}
}

void Shape::Plate(std::span<const V3> outline, double x0, double x1, const Paint &paint)
{
	/* Either way around is fine: a plate that is inside out would not be drawn in the game. */
	std::vector<V3> o(outline.begin(), outline.end());
	double area = 0;
	for (size_t i = 0; i < o.size(); i++) { const V3 a = o[i], b = o[(i + 1) % o.size()]; area += a.y * b.z - a.z * b.y; }
	if (area < 0) std::reverse(o.begin(), o.end());
	if (x0 > x1) std::swap(x0, x1);
	auto on = [](V3 p, double x) { p.x = x; return p; };
	for (size_t i = 0; i < o.size(); i++) {
		const V3 a = o[i], b = o[(i + 1) % o.size()];
		if (i > 0 && i + 1 < o.size()) {
			this->Tri(on(o[0], x1), on(a, x1), on(b, x1), paint);
			this->Tri(on(o[0], x0), on(b, x0), on(a, x0), paint);
		}
		this->Quad(on(a, x0), on(b, x0), on(b, x1), on(a, x1), paint);
	}
}

} // namespace rv::art
