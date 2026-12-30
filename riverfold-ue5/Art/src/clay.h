// Riverfold: draws soft pieces of clay in a flat picture: the distance to its edge gives each shape its light. For faces and icons.
#pragma once
#include "rvart/shape.h"
#include "rvart/safe.h"
#include <algorithm>
#include <string>

namespace rv::art::clay {

struct P { double x, y; };
using Line = std::vector<P>;
using Colour = SafeFunction<V3(double x, double y)>;

inline double Smooth(double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); }

/** A smooth curve through points. */
inline Line Curve(const Line &p, bool closed, int steps = 7)
{
	Line out;
	const int n = static_cast<int>(p.size()), parts = closed ? n : n - 1;
	auto at = [&](int i) { return closed ? p[(i + n) % n] : p[std::clamp(i, 0, n - 1)]; };
	for (int i = 0; i < parts; i++) for (int k = 0; k < steps; k++) {
		const P a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
		const double t = static_cast<double>(k) / steps;
		auto f = [t](double p0, double p1, double p2, double p3) { return p1 + .5 * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0))); };
		out.push_back({f(a.x, b.x, c.x, d.x), f(a.y, b.y, c.y, d.y)});
	}
	if (!closed) out.push_back(p.back());
	return out;
}
/** Adds the other side of a half that goes from the middle to the middle. */
inline Line Mirrored(Line half)
{
	Line out = half;
	for (size_t i = half.size(); i-- > 0;) if (std::abs(half[i].x) > 1e-9) out.push_back({-half[i].x, half[i].y});
	return out;
}
inline double ToLine(const P &a, const P &b, double x, double y, double *along = nullptr)
{
	const double dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy, t = l > 1e-12 ? std::clamp(((x - a.x) * dx + (y - a.y) * dy) / l, 0.0, 1.0) : 0;
	if (along) *along = t;
	return std::hypot(x - a.x - dx * t, y - a.y - dy * t);
}

/** How a shape catches the light. */
struct Clay {
	double puff = .12;  ///< Width of its round edge.
	double gloss = .10;
	double shadow = .3; ///< On what lies below it,
	double drop = .03;  ///< so far down.
	double soft = .05;
	double deep = .55;  ///< How strong the light changes.
};

class Canvas {
public:
	/** `zoom` above 1 comes closer, to the place `up` in the middle. */
	Canvas(int w, int h, double zoom = 1, double up = 0) : w(w), h(h), scale(2.0 / w / zoom), up(up), px(static_cast<size_t>(w) * h), there(px.size(), 0) {}

	void All(const Colour &c) { for (int j = 0; j < this->h; j++) for (int i = 0; i < this->w; i++) { this->px[j * this->w + i] = c(this->X(i), this->Y(j)); this->there[j * this->w + i] = 1; } }

	/** `far` is the distance to the edge, negative inside. x0 to y1 hold all of it. */
	void Put(const SafeFunction<double(double, double)> &far, double x0, double x1, double y0, double y1, const Colour &colour, const Clay &c, double alpha = 1)
	{
		const double room = c.soft + c.drop + 3 * this->scale;
		const int i0 = std::max(0, this->I(x0 - room)), i1 = std::min(this->w - 1, this->I(x1 + room) + 1), j0 = std::max(0, this->J(y1 + room)), j1 = std::min(this->h - 1, this->J(y0 - room) + 1);
		if (i1 <= i0 || j1 <= j0) return;
		const int nx = i1 - i0 + 1, ny = j1 - j0 + 1;
		std::vector<double> d(static_cast<size_t>(nx) * ny);
		for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) d[j * nx + i] = far(this->X(i0 + i), this->Y(j0 + j));
		auto at = [&](int i, int j) { return d[std::clamp(j, 0, ny - 1) * nx + std::clamp(i, 0, nx - 1)]; };
		if (c.shadow > 0) {
			const double down = c.drop / this->scale;
			for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
				const double u = i - down * .4, v = j - down, f = v - std::floor(v);
				const double q = at(static_cast<int>(std::floor(u)), static_cast<int>(std::floor(v))) * (1 - f) + at(static_cast<int>(std::floor(u)), static_cast<int>(std::floor(v)) + 1) * f;
				const double s = c.shadow * alpha * (1 - Smooth(-c.soft, c.soft, q));
				V3 &p = this->px[(j0 + j) * this->w + i0 + i];
				p = {p.x * (1 - s * .85), p.y * (1 - s), p.z * (1 - s)};
			}
		}
		for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
			const double q = at(i, j), cover = alpha * std::clamp(.5 - q / this->scale, 0.0, 1.0);
			if (cover <= 0) continue;
			double gx = at(i + 1, j) - at(i - 1, j), gy = at(i, j - 1) - at(i, j + 1);
			const double l = std::hypot(gx, gy), t = std::clamp(-q / c.puff, 0.0, 1.0), lean = std::cos(t * Pi / 2) * .93;
			if (l > 1e-9) { gx /= l; gy /= l; }
			const V3 n{gx * lean, gy * lean, std::sqrt(1 - lean * lean)};
			constexpr V3 LIGHT{-.42, .62, .66}, HALF{-.23, .34, .91};
			const double light = 1 + c.deep * (Dot(n, LIGHT) - .66), shine = c.gloss * std::pow(std::max(0.0, Dot(n, HALF)), 26);
			const double x = this->X(i0 + i), y = this->Y(j0 + j);
			V3 k = colour(x, y);
			/* Shadows are warm. */
			k = {k.x * std::pow(std::max(.05, light), .85), k.y * std::max(.05, light), k.z * std::pow(std::max(.05, light), 1.08)};
			k = k + V3{shine, shine * .97, shine * .9};
			V3 &p = this->px[(j0 + j) * this->w + i0 + i];
			p = Mix(p, k, cover);
			double &o = this->there[(j0 + j) * this->w + i0 + i];
			o += (1 - o) * cover;
		}
	}

	void Blob(double x, double y, double rx, double ry, const Colour &c, const Clay &clay, double turn = 0, double alpha = 1)
	{
		const double co = std::cos(turn), si = std::sin(turn), r = std::max(rx, ry);
		this->Put([=](double u, double v) {
			const double a = (u - x) * co + (v - y) * si, b = -(u - x) * si + (v - y) * co, k0 = std::hypot(a / rx, b / ry), k1 = std::hypot(a / (rx * rx), b / (ry * ry));
			return k1 < 1e-9 ? -std::min(rx, ry) : k0 * (k0 - 1) / k1;
		}, x - r, x + r, y - r, y + r, c, clay, alpha);
	}
	void Area(const Line &p, const Colour &c, const Clay &clay, double alpha = 1, double round = 0) ///< `round` makes it larger, with round corners.
	{
		P a{1e9, 1e9}, b{-1e9, -1e9};
		for (const P &q : p) { a = {std::min(a.x, q.x), std::min(a.y, q.y)}; b = {std::max(b.x, q.x), std::max(b.y, q.y)}; }
		this->Put([&](double x, double y) {
			double best = 1e9; bool in = false;
			for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
				best = std::min(best, ToLine(p[j], p[i], x, y));
				if ((p[i].y > y) != (p[j].y > y) && x < (p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x) in = !in;
			}
			return (in ? -best : best) - round;
		}, a.x - round, b.x + round, a.y - round, b.y + round, c, clay, alpha);
	}
	/** Line with a width that may change along it. */
	void Stroke(const Line &p, double r0, double r1, const Colour &c, const Clay &clay, double alpha = 1, double middle = -1)
	{
		const double r = std::max({r0, r1, middle});
		P a{1e9, 1e9}, b{-1e9, -1e9};
		for (const P &q : p) { a = {std::min(a.x, q.x), std::min(a.y, q.y)}; b = {std::max(b.x, q.x), std::max(b.y, q.y)}; }
		const double n = static_cast<double>(p.size() - 1);
		this->Put([&](double x, double y) {
			double best = 1e9;
			for (size_t i = 0; i + 1 < p.size(); i++) { double t; const double d = ToLine(p[i], p[i + 1], x, y, &t), s = (i + t) / n; const double wide = middle < 0 ? r0 + (r1 - r0) * s : s < .5 ? r0 + (middle - r0) * Smooth(0, .5, s) : middle + (r1 - middle) * Smooth(.5, 1, s); best = std::min(best, d - wide); }
			return best;
		}, a.x - r, b.x + r, a.y - r, b.y + r, c, clay, alpha);
	}
	/** A rim around all that is there now, below it. */
	void Rim(double wide, V3 colour)
	{
		const int r = static_cast<int>(std::ceil(wide / this->scale)) + 1;
		const std::vector<double> old = this->there;
		for (int j = 0; j < this->h; j++) for (int i = 0; i < this->w; i++) {
			double most = 0;
			for (int v = std::max(0, j - r); v <= std::min(this->h - 1, j + r); v++) for (int u = std::max(0, i - r); u <= std::min(this->w - 1, i + r); u++) {
				const double o = old[v * this->w + u];
				if (o > most) most = std::max(most, o * std::clamp(wide / this->scale + .5 - std::hypot(u - i, v - j), 0.0, 1.0));
			}
			double &o = this->there[j * this->w + i];
			const double add = (1 - o) * most;
			this->px[j * this->w + i] = this->px[j * this->w + i] + colour * add;
			o += add;
		}
	}
	std::vector<uint8_t> Bytes() const
	{
		std::vector<uint8_t> out; out.reserve(this->px.size() * 4);
		auto one = [](double v) { v = std::clamp(v, 0.0, 1.0); v = v <= .0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - .055; return static_cast<uint8_t>(std::lround(v * 255)); };
		for (size_t i = 0; i < this->px.size(); i++) { const double o = this->there[i], k = o > 1e-6 ? 1 / o : 0; const V3 p = this->px[i] * k; out.push_back(one(p.x)); out.push_back(one(p.y)); out.push_back(one(p.z)); out.push_back(static_cast<uint8_t>(std::lround(std::clamp(o, 0.0, 1.0) * 255))); }
		return out;
	}
	/** All that follows lands this much higher. */
	void Lift(double by) { this->up -= by; }
	double Tall() const { return this->h * this->scale; }

private:
	int w, h;
	double scale, up; ///< Of a pixel. The picture is 2 wide, with its middle at the origin and y up.
	std::vector<V3> px;        ///< Times how much is there.
	std::vector<double> there;
	double X(int i) const { return (i + .5 - this->w / 2.0) * this->scale; }
	double Y(int j) const { return (this->h / 2.0 - j - .5) * this->scale + this->up; }
	int I(double x) const { return static_cast<int>(std::floor(x / this->scale + this->w / 2.0)); }
	int J(double y) const { return static_cast<int>(std::floor(this->h / 2.0 - (y - this->up) / this->scale)); }
};

inline Colour Flat(V3 c) { return [c](double, double) { return c; }; }

} // namespace rv::art::clay
