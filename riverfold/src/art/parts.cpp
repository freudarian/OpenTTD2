/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file parts.cpp Implementation of the parts of models. */

#include "parts.h"

#include <cstring>

namespace rf::art {

using enum Material;

const char *MaterialName(Material material)
{
	static constexpr const char *NAMES[] = {"brick_red", "brick_buff", "stone", "plaster", "boards", "slate", "clay", "concrete", "paint", "window", "foliage", "leaves", "paving", "bark", "grass", "glow"};
	static_assert(std::size(NAMES) == MATERIALS);
	return NAMES[static_cast<size_t>(material)];
}

double TextureSize(Material material)
{
	static constexpr double SIZES[] = {1.8, 1.8, 2.4, 3.0, 2.0, 2.4, 2.4, 3.0, 2.0, 1.0, 2.0, 1.0, 2.4, 1.0, 6.0, 1.0};
	static_assert(std::size(SIZES) == MATERIALS);
	return SIZES[static_cast<size_t>(material)];
}

size_t Model::Triangles() const
{
	size_t n = 0;
	for (const Part &p : this->parts) n += p.indices.size() / 3;
	for (const Piece &m : this->pieces) for (const Part &p : m.parts) n += p.indices.size() / 3;
	return n;
}

Vec3 Piece::Turned(Vec3 v, double time) const
{
	if (this->motion == Motion::Slide) return v;
	const double part = 2 * PI * time / this->period, angle = this->motion == Motion::Turn ? part : this->reach * std::sin(part);
	const Vec3 a = this->axis, cross{a.y * v.z - a.z * v.y, a.z * v.x - a.x * v.z, a.x * v.y - a.y * v.x};
	return v * std::cos(angle) + cross * std::sin(angle) + a * ((a.x * v.x + a.y * v.y + a.z * v.z) * (1 - std::cos(angle)));
}

Vec3 Piece::At(Vec3 v, double time) const
{
	const Vec3 p = this->pivot + this->Turned(v, time);
	return this->motion == Motion::Slide ? p + this->axis * (this->reach * std::sin(2 * PI * time / this->period)) : p;
}

void Model::Freeze(double time)
{
	for (const Piece &m : this->pieces) {
		for (size_t i = 0; i < MATERIALS; i++) {
			Part &to = this->parts[i];
			const uint32_t first = static_cast<uint32_t>(to.vertices.size());
			for (Part::Vertex v : m.parts[i].vertices) {
				const Vec3 p = m.At({v.pos[0], v.pos[1], v.pos[2]}, time), n = m.Turned({v.normal[0], v.normal[1], v.normal[2]}, time);
				const double from[] = {p.x, p.y, p.z, n.x, n.y, n.z};
				for (int k = 0; k < 3; k++) {
					v.pos[k] = static_cast<float>(from[k]);
					v.normal[k] = static_cast<float>(from[k + 3]);
				}
				to.vertices.push_back(v);
			}
			for (uint32_t k : m.parts[i].indices) to.indices.push_back(first + k);
		}
	}
	this->pieces.clear();
}

static float Linear(double c)
{
	c = std::clamp(c, 0.0, 1.0);
	return static_cast<float>(c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4));
}

static P3 OutOf(P3 u) { return Cross(u, UP); }

void Builder::Mark(Anchor::Kind kind, P3 at)
{
	if (this->bend) at = this->bend(at);
	this->model.anchors.push_back({kind, {-at.y, at.z, at.x}});
}

double Builder::Bell(double size)
{
	/* Close enough to a bell curve for leaves. */
	return (this->dice.Next() + this->dice.Next() + this->dice.Next() - 1.5) * 2 * size;
}

void Builder::Start(Piece::Motion motion, P3 at, P3 axis, double period, double reach)
{
	this->moving = true;
	axis = Unit(axis);
	if (this->bend) {
		const P3 to = this->bend(at);
		axis = Unit(this->bend(at + axis * .01) - to);
		at = to;
	}
	this->pivot = at;
	this->model.pieces.push_back({motion, {-at.y, at.z, at.x}, {-axis.y, axis.z, axis.x}, reach, period, {}});
}

void Builder::Polygon(std::span<const P3> p, Finish f, const Vec2 *uv, const P3 *normals)
{
	P3 n;
	for (size_t i = 0; i < p.size(); i++) n = n + Cross(p[i], p[(i + 1) % p.size()]); // Also right when two corners are at one place.
	if (Length(n) < 1e-9) return;
	n = Unit(n);
	if (this->snow && n.z > .4 && f.material != Window && f.material != Glow && f.material != Leaves) f = {Plaster, {.97, .98, 1}};
	const P3 u = std::abs(n.z) > 0.999 ? RIGHT : Unit(Cross(UP, n)), v = Cross(n, u);
	const double size = TextureSize(f.material);
	Part &part = (this->moving ? this->model.pieces.back().parts : this->model.parts)[static_cast<size_t>(f.material)];
	const P3 from = this->moving ? this->pivot : P3{};
	const uint32_t first = static_cast<uint32_t>(part.vertices.size());
	const float r = Linear(f.tint.r), g = Linear(f.tint.g), b = Linear(f.tint.b);
	for (size_t i = 0; i < p.size(); i++) {
		P3 m = normals != nullptr ? normals[i] : n, at = p[i];
		const Vec2 t = uv != nullptr ? uv[i] : Vec2{Dot(p[i], u) / size, Dot(p[i], v) / size};
		if (this->bend) {
			at = this->bend(p[i]);
			m = Unit(this->bend(p[i] + m * .01) - at);
		}
		at = at - from;
		/* From the axes of the builders to those of the game. Images have their first row on top. */
		part.vertices.push_back({{static_cast<float>(-at.y), static_cast<float>(at.z), static_cast<float>(at.x)},
			{static_cast<float>(-m.y), static_cast<float>(m.z), static_cast<float>(m.x)}, {static_cast<float>(t.x), static_cast<float>(1 - t.z)}, {r, g, b}});
	}
	for (uint32_t i = 2; i < p.size(); i++) part.indices.insert(part.indices.end(), {first, first + i, first + i - 1});
}

void Builder::Box(P3 low, P3 high, Finish f, const char *skip, P3 o, P3 u)
{
	const P3 n = OutOf(u);
	auto p = [&](int x, int y, int z) { return o + u * (x ? high.x : low.x) + n * (y ? high.y : low.y) + UP * (z ? high.z : low.z); };
	auto has = [skip](char c) { return std::strchr(skip, c) == nullptr; };
	if (has('f')) this->Polygon({p(0, 1, 0), p(1, 1, 0), p(1, 1, 1), p(0, 1, 1)}, f);
	if (has('b')) this->Polygon({p(1, 0, 0), p(0, 0, 0), p(0, 0, 1), p(1, 0, 1)}, f);
	if (has('l')) this->Polygon({p(0, 0, 0), p(0, 1, 0), p(0, 1, 1), p(0, 0, 1)}, f);
	if (has('r')) this->Polygon({p(1, 1, 0), p(1, 0, 0), p(1, 0, 1), p(1, 1, 1)}, f);
	if (has('t')) this->Polygon({p(0, 1, 1), p(1, 1, 1), p(1, 0, 1), p(0, 0, 1)}, f);
	if (has('d')) this->Polygon({p(0, 0, 0), p(1, 0, 0), p(1, 1, 0), p(0, 1, 0)}, f);
}

void Builder::Block(P3 low, P3 high, Finish f, const char *skip)
{
	this->Box({low.x, -high.y, low.z}, {high.x, -low.y, high.z}, f, skip, {}, RIGHT);
}

void Builder::Beam(P3 a, P3 b, double width, double height, Finish f)
{
	const P3 n = Unit(b - a), u = Unit(Cross(n, std::abs(n.z) < .95 ? UP : AWAY)), t = Cross(u, n);
	const P3 c[] = {u * (-width / 2) - t * (height / 2), u * (width / 2) - t * (height / 2), u * (width / 2) + t * (height / 2), u * (-width / 2) + t * (height / 2)};
	for (int i = 0; i < 4; i++) {
		const int j = (i + 1) % 4;
		this->Polygon({a + c[i], a + c[j], b + c[j], b + c[i]}, f);
	}
	this->Polygon({b + c[0], b + c[1], b + c[2], b + c[3]}, f);
	this->Polygon({a + c[3], a + c[2], a + c[1], a + c[0]}, f);
}

void Builder::Cylinder(P3 a, P3 b, double r0, double r1, int sides, Finish f, bool cap)
{
	const P3 d = Unit(b - a), x = Unit(Cross(std::abs(d.z) < .9 ? UP : RIGHT, d)), y = Cross(d, x);
	const double size = TextureSize(f.material), wide = 2 * PI * std::max(r0, r1) / size / sides, tall = Length(b - a) / size;
	std::vector<P3> ring;
	for (int i = 0; i < sides; i++) ring.push_back(x * std::cos(2 * PI * i / sides) + y * std::sin(2 * PI * i / sides));
	for (int i = 0; i < sides; i++) {
		const P3 c = ring[i], e = ring[(i + 1) % sides];
		const P3 p[] = {a + c * r0, a + e * r0, b + e * r1, b + c * r1}, n[] = {c, e, e, c};
		const Vec2 uv[] = {{i * wide, 0}, {(i + 1) * wide, 0}, {(i + 1) * wide, tall}, {i * wide, tall}};
		this->Polygon(p, f, uv, n);
	}
	if (!cap || r1 < .01) return;
	for (P3 &p : ring) p = b + p * r1;
	this->Polygon(ring, f);
}

void Builder::Turned(P3 foot, std::initializer_list<Vec2> outline, int sides, Finish f, double squeeze)
{
	const double size = TextureSize(f.material);
	double at = 0;
	for (const Vec2 *q = outline.begin(); q + 1 != outline.end(); q++) {
		const Vec2 a = q[0], b = q[1];
		const double long_side = Distance(a, b);
		const Vec2 n2 = long_side > 0 ? Vec2{(b.z - a.z) / long_side, (a.x - b.x) / long_side} : Vec2{1, 0};
		for (int i = 0; i < sides; i++) {
			auto way = [&](int k) { const double t = 2 * PI * k / sides; return P3{std::cos(t), std::sin(t) * squeeze, 0}; };
			const P3 c = way(i), e = way(i + 1);
			const P3 p[] = {foot + c * a.x + UP * a.z, foot + e * a.x + UP * a.z, foot + e * b.x + UP * b.z, foot + c * b.x + UP * b.z};
			const P3 n[] = {Unit(c * n2.x + UP * n2.z), Unit(e * n2.x + UP * n2.z), Unit(e * n2.x + UP * n2.z), Unit(c * n2.x + UP * n2.z)};
			const double w = 2 * PI * std::max(a.x, b.x) / sides / size;
			const Vec2 uv[] = {{i * w, at / size}, {(i + 1) * w, at / size}, {(i + 1) * w, (at + long_side) / size}, {i * w, (at + long_side) / size}};
			this->Polygon(p, f, uv, n);
		}
		at += long_side;
	}
}

void Builder::Ball(P3 middle, P3 r, int sides, Finish f)
{
	const int rows = std::max(2, sides / 2);
	auto way = [&](int i, int k) { const double a = 2 * PI * i / sides, b = PI * k / rows - PI / 2; return P3{std::cos(a) * std::cos(b), std::sin(a) * std::cos(b), std::sin(b)}; };
	for (int k = 0; k < rows; k++) {
		for (int i = 0; i < sides; i++) {
			const P3 n[] = {way(i, k), way(i + 1, k), way(i + 1, k + 1), way(i, k + 1)};
			P3 p[4];
			for (int j = 0; j < 4; j++) p[j] = middle + P3{n[j].x * r.x, n[j].y * r.y, n[j].z * r.z};
			this->Polygon(p, f, nullptr, n);
		}
	}
}

/* ---- Walls and openings. ---- */

void Builder::Pane(P3 a, P3 b, P3 c, P3 d, bool dark)
{
	/* The texture has 4 by 4 windows. Those in every fifth place are rooms without curtains. */
	const int i = static_cast<int>(dark ? this->dice.Pick(4) * 5 : this->dice.Pick(16));
	const double x = i % 4 / 4.0, y = 1 - (i / 4 + 1) / 4.0, e = .004;
	const P3 p[] = {a, b, c, d};
	const Vec2 uv[] = {{x + e, y + e}, {x + .25 - e, y + e}, {x + .25 - e, y + .25 - e}, {x + e, y + .25 - e}};
	this->Polygon(p, {Window, {}}, uv);
}

void Builder::Wall(P3 o, P3 u, double width, double z0, double z1, Finish f, const Openings &openings)
{
	auto p = [&](double x, double z) { return o + u * x + UP * z; };
	std::vector<double> levels{z0, z1};
	std::vector<const Opening *> holes;
	if (this->Near()) {
		for (const Opening &w : openings) {
			holes.push_back(&w);
			levels.insert(levels.end(), {w.z, w.Top()});
		}
	}
	std::sort(levels.begin(), levels.end());
	std::sort(holes.begin(), holes.end(), [](const Opening *a, const Opening *b) { return a->x < b->x; });
	for (size_t i = 0; i + 1 < levels.size(); i++) {
		const double a = std::max(z0, levels[i]), b = std::min(z1, levels[i + 1]);
		if (b - a < 1e-6) continue;
		double x = 0;
		for (const Opening *w : holes) {
			if (w->z > a + 1e-6 || w->Top() < b - 1e-6) continue;
			if (w->x > x + 1e-6) this->Polygon({p(x, a), p(w->x, a), p(w->x, b), p(x, b)}, f);
			x = w->Right();
		}
		if (x < width - 1e-6) this->Polygon({p(x, a), p(width, a), p(width, b), p(x, b)}, f);
	}
	for (const Opening &w : openings) this->AddOpening(o, u, w, f);
}

void Builder::AddOpening(P3 o, P3 u, const Opening &w, Finish wall)
{
	const P3 n = OutOf(u);
	const bool flat = !this->Near();
	const double d = flat ? .03 : -w.deep, f = look::FRAME;
	const double x = w.x, z = w.z, r = w.Right(), t = w.Top();
	auto p = [&](double a, double b, double e = 0) { return o + u * a + UP * b + n * e; };
	auto quad = [&](double x0, double z0, double x1, double z1, double e, Tint c) { this->Polygon({p(x0, z0, e), p(x1, z0, e), p(x1, z1, e), p(x0, z1, e)}, {Paint, c}); };

	if (this->Far()) {
		if (w.door) {
			quad(x, z, r, t, d, w.leaf);
		} else {
			this->Pane(p(x, z, d), p(r, z, d), p(r, t, d), p(x, t, d), w.dark);
		}
		return;
	}
	if (flat) {
		quad(x - .04, z - .06, r + .04, t + .04, d - .01, w.frame);
	} else {
		const Finish shade{wall.material, wall.tint * .9};
		this->Polygon({p(x, z), p(x, z, d), p(x, t, d), p(x, t)}, shade);
		this->Polygon({p(r, z, d), p(r, z), p(r, t), p(r, t, d)}, shade);
		this->Polygon({p(x, t, d), p(r, t, d), p(r, t), p(x, t)}, shade);
		if (!w.door) this->Polygon({p(x, z), p(r, z), p(r, z, d), p(x, z, d)}, shade);
		quad(x, z, x + f, t, d + .03, w.frame);
		quad(r - f, z, r, t, d + .03, w.frame);
		quad(x + f, t - f, r - f, t, d + .03, w.frame);
	}

	if (w.door) {
		const double light = w.height > 2.3 ? w.light : 0, top = t - f - light;
		quad(x + f, z, r - f, top, d + .01, w.leaf);
		if (light > 0) this->Pane(p(x + f, top + f, d + .012), p(r - f, top + f, d + .012), p(r - f, t - f, d + .012), p(x + f, t - f, d + .012), true);
		if (flat) return;
		const double a = x + f, m = w.width - 2 * f;
		const Tint panel{std::min(1.0, w.leaf.r * 1.25), std::min(1.0, w.leaf.g * 1.25), std::min(1.0, w.leaf.b * 1.25)};
		for (double px : {.14, .56}) {
			for (Vec2 q : {Vec2{.12, .30}, Vec2{.50, .40}}) this->Box({a + px * m, d + .01, z + (top - z) * q.x}, {a + (px + .30) * m, d + .035, z + (top - z) * (q.x + q.z)}, {Paint, panel}, "b", o, u);
		}
		this->Box({x - .1, 0, z - .16}, {r + .1, .34, z}, {Stone, {}}, "bd", o, u);
		return;
	}

	const double g = d + (flat ? .012 : 0);
	this->Pane(p(x + f / 2, z + f / 2, g), p(r - f / 2, z + f / 2, g), p(r - f / 2, t - f / 2, g), p(x + f / 2, t - f / 2, g), w.dark);
	if (w.dress) this->Dress(o, u, w);
	if (flat) return;
	quad(x + f, z, r - f, z + f, d + .03, w.frame);

	if (w.arch > 0) { // The wall comes down in both corners, and the head is a ring of stones.
		constexpr int STEPS = 8;
		const double c = w.Middle(), half = w.width / 2, rise = std::min(half, w.arch * w.width), wide = 1 + .22 / half, tall = 1 + .22 / rise, foot = t - rise;
		for (int i = 0; i < STEPS; i++) {
			const double a0 = PI * i / STEPS, a1 = PI * (i + 1) / STEPS;
			const double ax = -half * std::cos(a0), az = rise * std::sin(a0), bx = -half * std::cos(a1), bz = rise * std::sin(a1);
			this->Polygon({p(c + ax, foot + az), p(c + bx, foot + bz), p(c + bx, t), p(c + ax, t)}, wall);
			this->Polygon({p(c + ax, foot + az, d), p(c + bx, foot + bz, d), p(c + bx, foot + bz), p(c + ax, foot + az)}, {wall.material, wall.tint * .8});
			const P3 go = p(c + ax * wide, foot + az * tall, .035), ho = p(c + bx * wide, foot + bz * tall, .035);
			this->Polygon({p(c + ax, foot + az, .035), p(c + bx, foot + bz, .035), ho, go}, {Plaster, w.trim});
			this->Polygon({go, ho, ho - n * .035, go - n * .035}, {Plaster, w.trim});
		}
	}
	const double b = look::BAR, k = look::TRIM;
	for (int i = 1; i < w.columns; i++) { const double c = x + w.width * i / w.columns; quad(c - b / 2, z + f, c + b / 2, t - f, d + .025, w.frame); }
	for (int i = 1; i < w.rows; i++) { const double c = z + w.height * i / w.rows; quad(x + f, c - b * .6, r - f, c + b * .6, d + .028, w.frame); }
	const Finish trim{Plaster, w.trim};
	if (w.sill) this->Box({x - .08, 0, z - .10 * k}, {r + .08, .09 * k, z}, trim, "b", o, u);
	if (w.head && w.arch <= 0) this->Box({x - .10, 0, t}, {r + .10, .03 * k, t + .20 * k}, trim, "b", o, u);
	if (w.surround) {
		for (double a : {x - .13 * k, r}) this->Box({a, 0, z}, {a + .13 * k, .04 * k, t}, trim, "bdt", o, u);
	}
}

void Builder::Dress(P3 o, P3 u, const Opening &w)
{
	const bool open = this->dice.Next() < .94, box = this->dice.Next() < this->flowers;
	if (this->shutters && open && w.width < 1.45) {
		const Tint c = *this->shutters;
		const double s = w.width * .48;
		for (double a : {w.x - s - .05, w.Right() + .05}) {
			this->Box({a, 0, w.z - .03}, {a + s, .05, w.Top() + .03}, {Paint, c}, this->Near() ? "b" : "blrtd", o, u);
			if (!this->Near()) continue;
			for (double k : {.08, .53}) this->Box({a + .07, .05, w.z + w.height * k}, {a + s - .07, .056, w.z + w.height * (k + .39)}, {Paint, c * .78}, "blrtd", o, u);
		}
	}
	if (box) this->FlowerBox(o + u * w.Middle() + UP * (w.z - .08), u, w.width * .95);
}

void Builder::FlowerBox(P3 at, P3 u, double w)
{
	const P3 n = OutOf(u);
	const Tint wood = this->Any(look::TIMBERS), colour = this->Any(look::BLOSSOMS);
	this->Box({-w / 2, .02, -.2}, {w / 2, .27, .02}, {Paint, wood}, "b", at, u);
	if (!this->Near()) {
		this->Box({-w / 2, .04, .02}, {w / 2, .25, .2}, {Foliage, {}}, "bd", at, u);
		return;
	}
	for (int i = 0; i < std::max(2, static_cast<int>(w / .3)); i++) this->Leaf(at + u * (this->dice.Between(-.4, .4) * w) + n * .15 + UP * .1, Unit(n + UP * .6), .24);
	for (int i = 0; i < static_cast<int>(w * 9); i++) {
		const P3 c = at + u * (this->dice.Between(-.5, .5) * w) + n * this->dice.Between(.2, .36) + UP * this->dice.Between(-.02, .28);
		this->Flower(c, Unit(n + UP * this->dice.Between(.2, 1.2)), this->dice.Between(.05, .08), colour);
	}
}

void Builder::Body(P3 low, P3 high, Finish f, const Openings &front, const Openings &right, const Openings &back, const Openings &left)
{
	this->Wall({low.x, low.y, 0}, RIGHT, high.x - low.x, low.z, high.z, f, front);
	this->Wall({high.x, low.y, 0}, AWAY, high.y - low.y, low.z, high.z, f, right);
	this->Wall({high.x, high.y, 0}, -RIGHT, high.x - low.x, low.z, high.z, f, back);
	this->Wall({low.x, high.y, 0}, -AWAY, high.y - low.y, low.z, high.z, f, left);
}

void Builder::Attic(P3 o, P3 u, double x, double z, double w, double h, Tint frame, bool round)
{
	const P3 n = OutOf(u);
	const int sides = round ? (this->Near() ? 12 : 8) : 4;
	const double s = round ? 1 : std::sqrt(2.0);
	std::vector<P3> glass;
	std::vector<Vec2> uv;
	for (int i = 0; i < sides; i++) {
		auto at = [&](int k, double edge, double out) {
			const double a = 2 * PI * (k + .5) / sides;
			return o + u * (x + std::cos(a) * s * (w / 2 + edge)) + UP * (z + std::sin(a) * s * (h / 2 + edge)) + n * out;
		};
		this->Polygon({at(i, .09, .07), at(i + 1, .09, .07), at(i + 1, 0, .07), at(i, 0, .07)}, {Paint, frame});
		if (this->Near()) this->Polygon({at(i, .09, 0), at(i + 1, .09, 0), at(i + 1, .09, .07), at(i, .09, .07)}, {Paint, frame});
		glass.push_back(at(i, 0, .03));
		const double a = 2 * PI * (i + .5) / sides;
		uv.push_back({.125 + .1 * std::cos(a), .625 + .1 * std::sin(a)});
	}
	this->Polygon(glass, {Window, {}}, uv.data());
	if (!this->Near()) return;
	const double b = look::BAR;
	this->Box({x - b / 2, .03, z - h / 2}, {x + b / 2, .05, z + h / 2}, {Paint, frame}, "b", o, u);
	this->Box({x - w / 2, .03, z - b / 2}, {x + w / 2, .05, z + b / 2}, {Paint, frame}, "b", o, u);
}

/* ---- Roofs. ---- */

void Builder::Slab(std::span<const P3> p, double thick, Material roof, Tint edge, Tint tint)
{
	this->Polygon(p, {roof, tint});
	if (this->Far()) return;
	const P3 n = Unit(Cross(p[1] - p[0], p[2] - p[0]));
	const P3 down = UP * (-thick / std::max(.3, n.z)); // Straight down, so that two slopes meet at the ridge.
	std::vector<P3> low;
	for (size_t i = p.size(); i-- > 0;) low.push_back(p[i] + down);
	this->Polygon(low, {Paint, edge});
	for (size_t i = 0; i < p.size(); i++) {
		const size_t j = (i + 1) % p.size();
		this->Polygon({p[i] + down, p[j] + down, p[j], p[i]}, {Paint, edge});
	}
}

void Builder::Ridge(P3 a, P3 b, Finish roof, double radius)
{
	if (!this->Near()) return;
	const double r = radius * look::TRIM;
	const P3 d = Unit(b - a), side = Unit(Cross(d, UP)), up = Cross(side, d);
	P3 arc[4];
	for (int i = 0; i < 4; i++) { const double t = PI * i / 3; arc[i] = side * (std::cos(t) * r) + up * (std::sin(t) * r * .9 - .02); }
	for (int i = 0; i < 3; i++) this->Polygon({a + arc[i + 1], a + arc[i], b + arc[i], b + arc[i + 1]}, {roof.material, roof.tint * .92});
	this->Polygon({a + arc[0], a + arc[1], a + arc[2], a + arc[3]}, {roof.material, roof.tint * .8});
	this->Polygon({b + arc[3], b + arc[2], b + arc[1], b + arc[0]}, {roof.material, roof.tint * .8});
}

void Builder::Gutter(P3 a, P3 b, P3 out, double pipe)
{
	const double length = Length(b - a);
	if (!this->Near() || length < .5) return;
	const P3 u = Unit(Cross(UP, out)); // From left to right, seen from outside.
	const P3 o = Dot(b - a, u) > 0 ? a : b;
	this->Box({0, 0, -.12}, {length, .12, 0}, {Paint, look::DARK}, "", o, u);
	if (pipe >= 0) this->Box({length * pipe - .04, -look::EAVES + .02, -o.z}, {length * pipe + .04, -look::EAVES + .1, -.1}, {Paint, look::DARK}, "dt", o, u);
}

double Builder::AddGable(const Gable &g)
{
	const double rise = std::tan(g.pitch * PI / 180), e = g.over < 0 ? look::EAVES : g.over, ends = g.over < 0 ? .22 * look::TRIM : g.over, k = look::ROOF / std::max(.3, std::cos(g.pitch * PI / 180));
	const double half = (g.along_x ? g.y1 - g.y0 : g.x1 - g.x0) / 2, top = g.eaves + half * rise, low = g.eaves - e * rise + k;
	if (g.along_x) {
		const double m = (g.y0 + g.y1) / 2, a = g.x0 - (g.start ? ends : 0), b = g.x1 + (g.end ? ends : 0);
		const P3 front[] = {{a, g.y0 - e, low}, {b, g.y0 - e, low}, {b, m, top + k}, {a, m, top + k}}, back[] = {{b, g.y1 + e, low}, {a, g.y1 + e, low}, {a, m, top + k}, {b, m, top + k}};
		this->Slab(front, look::ROOF, g.roof.material, g.verge, g.roof.tint);
		this->Slab(back, look::ROOF, g.roof.material, g.verge, g.roof.tint);
		if (g.start) this->Polygon({{g.x0, g.y1, g.eaves}, {g.x0, g.y0, g.eaves}, {g.x0, m, top}}, g.wall);
		if (g.end) this->Polygon({{g.x1, g.y0, g.eaves}, {g.x1, g.y1, g.eaves}, {g.x1, m, top}}, g.wall);
		this->Ridge({a, m, top + k}, {b, m, top + k}, g.roof);
	} else {
		const double m = (g.x0 + g.x1) / 2, a = g.y0 - (g.start ? ends : 0), b = g.y1 + (g.end ? ends : 0);
		const P3 left[] = {{g.x0 - e, b, low}, {g.x0 - e, a, low}, {m, a, top + k}, {m, b, top + k}}, right[] = {{g.x1 + e, a, low}, {g.x1 + e, b, low}, {m, b, top + k}, {m, a, top + k}};
		this->Slab(left, look::ROOF, g.roof.material, g.verge, g.roof.tint);
		this->Slab(right, look::ROOF, g.roof.material, g.verge, g.roof.tint);
		if (g.start) this->Polygon({{g.x0, g.y0, g.eaves}, {g.x1, g.y0, g.eaves}, {m, g.y0, top}}, g.wall);
		if (g.end) this->Polygon({{g.x1, g.y1, g.eaves}, {g.x0, g.y1, g.eaves}, {m, g.y1, top}}, g.wall);
		this->Ridge({m, a, top + k}, {m, b, top + k}, g.roof);
	}
	return top;
}

double Builder::Hip(double x0, double x1, double y0, double y1, double eaves, double pitch, Finish roof, Tint edge)
{
	const double e = std::min(look::EAVES, .07 * std::min(x1 - x0, y1 - y0)), k = look::ROOF, rise = std::tan(pitch * PI / 180);
	x0 -= e; x1 += e; y0 -= e; y1 += e;
	const double half = std::min(x1 - x0, y1 - y0) / 2, z = eaves - e * rise * .35 + k, top = z + half * rise;
	const P3 c[] = {{x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}};
	const bool wide = x1 - x0 >= y1 - y0;
	const P3 a = wide ? P3{x0 + half, (y0 + y1) / 2, top} : P3{(x0 + x1) / 2, y0 + half, top}, b = wide ? P3{x1 - half, (y0 + y1) / 2, top} : P3{(x0 + x1) / 2, y1 - half, top};
	if (wide) {
		this->Polygon({c[0], c[1], b, a}, roof);
		this->Polygon({c[1], c[2], b}, roof);
		this->Polygon({c[2], c[3], a, b}, roof);
		this->Polygon({c[3], c[0], a}, roof);
	} else {
		this->Polygon({c[0], c[1], a}, roof);
		this->Polygon({c[1], c[2], b, a}, roof);
		this->Polygon({c[2], c[3], b}, roof);
		this->Polygon({c[3], c[0], a, b}, roof);
	}
	if (!this->Far()) {
		for (int i = 0; i < 4; i++) this->Polygon({c[i] - UP * k, c[(i + 1) % 4] - UP * k, c[(i + 1) % 4], c[i]}, {Paint, edge});
		this->Polygon({c[3] - UP * k, c[2] - UP * k, c[1] - UP * k, c[0] - UP * k}, {Paint, edge});
	}
	if (Length(b - a) > .3) this->Ridge(a, b, roof);
	this->Ridge(c[0], a, roof, .1);
	this->Ridge(c[2], b, roof, .1);
	this->Ridge(c[1], wide ? b : a, roof, .1);
	this->Ridge(c[3], wide ? a : b, roof, .1);
	return top;
}

void Builder::Spire(double x, double y, double half, double z0, double z1, Finish roof, int sides)
{
	const double r = sides == 4 ? half * std::sqrt(2.0) : half;
	auto at = [&](int i) { const double a = 2 * PI * (i + .5) / sides; return P3{x + r * std::cos(a), y + r * std::sin(a), z0}; };
	const P3 top{x, y, z1};
	std::vector<P3> below;
	for (int i = 0; i < sides; i++) {
		this->Polygon({at(i), at(i + 1), top}, roof);
		below.push_back(at(sides - i));
		if (sides == 4) this->Ridge(at(i), top, roof, .08);
	}
	if (!this->Far()) this->Polygon(below, {Paint, look::WHITE});
	if (!this->Near()) return;
	this->Cylinder(top - UP * .2, top + UP * .7, .05, .03, 6, {Paint, look::DARK});
	this->Ball(top + UP * .75, {.11, .11, .11}, 6, {Paint, {.95, .75, .35}});
}

void Builder::Chimney(double x, double y, double z0, double z1, Material wall, double w, double d, int pots)
{
	this->Block({x - w / 2, y - d / 2, z0}, {x + w / 2, y + d / 2, z1}, {wall, PLAIN * .92}, "d");
	this->Mark(Anchor::Kind::Smoke, {x, y, z1 + (pots > 0 ? .45 : .1)});
	if (!this->Near()) return;
	const double t = .07 * look::TRIM;
	this->Block({x - w / 2 - t, y - d / 2 - t, z1 - .28}, {x + w / 2 + t, y + d / 2 + t, z1 - .12}, {wall, PLAIN * .85});
	this->Block({x - w / 2 - t * .4, y - d / 2 - t * .4, z1}, {x + w / 2 + t * .4, y + d / 2 + t * .4, z1 + .06}, {Plaster, look::STONE}, "d");
	for (int i = 0; i < pots; i++) {
		const double c = y - d / 2 + d * (i + .5) / pots;
		this->Cylinder({x, c, z1}, {x, c, z1 + .42}, .13, .10, 8, {Plaster, look::POT});
	}
}

void Builder::Dormer(P3 o, P3 u, double w, double h, double deep, Tint tint)
{
	const P3 n = OutOf(u), a = o - u * (w / 2), b = o + u * (w / 2);
	if (this->Far()) {
		this->Pane(a + n * .1, b + n * .1, b + n * .1 + UP * h, a + n * .1 + UP * h);
		return;
	}
	Opening hole{.17, o.z + .15, w - .34, h - .35};
	hole.sill = hole.head = hole.dress = false;
	hole.deep = .08;
	this->Wall({a.x, a.y, 0}, u, w, o.z, o.z + h, {Paint, tint}, {hole});
	this->Polygon({a - n * deep, a, a + UP * h, a - n * deep + UP * h}, {Paint, look::LEAD});
	this->Polygon({b, b - n * deep, b - n * deep + UP * h, b + UP * h}, {Paint, look::LEAD});
	const double e = .1 * look::TRIM;
	this->Box({-e, -deep, h}, {w + e, e, h + .12}, {Paint, look::LEAD}, "b", a, u);
}

/* ---- Where the building meets the ground. ---- */

void Builder::Foot(const Place &place, double x0, double x1, double y0, double y1, Finish f)
{
	double low = 0;
	for (double x : {x0, (x0 + x1) / 2, x1}) for (double y : {y0, (y0 + y1) / 2, y1}) low = std::min(low, place.Ground(x, y));
	const double out = .09;
	this->Block({x0 - out, y0 - out, low - .6}, {x1 + out, y1 + out, .30}, f, this->Far() ? "td" : "d");
	if (!this->Near()) return;
	this->Block({x0 - out - .05, y0 - out - .05, .22}, {x1 + out + .05, y1 + out + .05, .32}, {Plaster, look::STONE});
	/* Cellar windows where the slope leaves room for them. */
	for (double x : {x0 - out, x1 + out}) {
		const bool left = x < x0;
		for (double at : {.3, .7}) {
			const double y = y0 + (y1 - y0) * at;
			if (y1 - y0 > 3 && place.Ground(x, y) < -1.6) this->Attic({x, left ? y1 : y0, 0}, left ? -AWAY : AWAY, (y1 - y0) * (left ? 1 - at : at), -.75, .7, .5, look::WHITE, false);
		}
	}
}

double Builder::Steps(const Place &place, double x, double y, double width, double landing)
{
	constexpr double RISE = .18, TREAD = .28;
	const Finish stone{Paving, {}};
	double out = y - landing;
	const double ground = std::min(0.0, place.Ground(x, out));
	this->Block({x - width / 2, out, ground - .7}, {x + width / 2, y, .14}, stone, "db");
	const int count = std::clamp(static_cast<int>(std::ceil((.14 - ground) / RISE)) - 1, 0, 16);
	for (int i = 0; i < count; i++) {
		const double z = .14 - RISE * (i + 1);
		out -= TREAD;
		if (!this->Far()) this->Block({x - width / 2, out, std::min(ground, place.Ground(x, out)) - .7}, {x + width / 2, out + TREAD, z}, stone, "db");
	}
	if (count > 3 && this->Near()) { // Long steps get a rail.
		for (double s : {-1.0, 1.0}) {
			const double q = x + s * (width / 2 - .06);
			this->Rail({q, y - landing, .14}, {q, out + TREAD / 2, .14 - RISE * count}, .95, look::DARK);
		}
	}
	return out;
}

void Builder::Path(const Place &place, double x0, double x1, double y0, double y1)
{
	if (this->Far()) return;
	const int nx = std::max(1, static_cast<int>(std::lround((x1 - x0) / 4))), ny = std::max(1, static_cast<int>(std::lround((y1 - y0) / 2)));
	auto at = [&](int i, int j, double up) { const double x = x0 + (x1 - x0) * i / nx, y = y0 + (y1 - y0) * j / ny; return P3{x, y, place.Ground(x, y) + up}; };
	constexpr double TOP = .08, LOW = -.3;
	for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++) this->Polygon({at(i, j, TOP), at(i + 1, j, TOP), at(i + 1, j + 1, TOP), at(i, j + 1, TOP)}, {Paving, {}});
	for (int j = 0; j < ny; j++) {
		this->Polygon({at(0, j + 1, LOW), at(0, j, LOW), at(0, j, TOP), at(0, j + 1, TOP)}, {Paving, PLAIN * .8});
		this->Polygon({at(nx, j, LOW), at(nx, j + 1, LOW), at(nx, j + 1, TOP), at(nx, j, TOP)}, {Paving, PLAIN * .8});
	}
	for (int i = 0; i < nx; i++) this->Polygon({at(i, 0, LOW), at(i + 1, 0, LOW), at(i + 1, 0, TOP), at(i, 0, TOP)}, {Paving, PLAIN * .8});
}

void Builder::Rail(P3 a, P3 b, double height, Tint colour)
{
	const Finish f{Paint, colour};
	for (P3 e : {a, b}) this->Beam(e, e + UP * height, .05, .05, f);
	this->Beam(a + UP * height, b + UP * height, .06, .06, f);
	if (this->Near()) this->Beam(a + UP * (height / 2), b + UP * (height / 2), .035, .035, f);
}

void Builder::Lamp(P3 at, P3 out)
{
	const P3 end = at + out * .22;
	this->Mark(Anchor::Kind::Lamp, end + UP * .13);
	if (!this->Near()) return;
	this->Beam(at + UP * .3, end + UP * .3, .04, .04, {Paint, look::DARK});
	this->Cylinder(end, end + UP * .26, .07, .10, 6, {Glow, {1, .90, .62}});
	this->Cylinder(end + UP * .26, end + UP * .4, .13, .02, 6, {Paint, look::DARK});
}

void Builder::Awning(P3 o, P3 u, double x0, double x1, double low, double high, double out, Tint colour)
{
	const P3 n = OutOf(u);
	const int stripes = this->Near() ? std::max(3, static_cast<int>((x1 - x0) / .33) | 1) : 1;
	auto p = [&](double x, double z, double e) { return o + u * x + UP * z + n * e; };
	for (int i = 0; i < stripes; i++) {
		const double a = x0 + (x1 - x0) * i / stripes, b = x0 + (x1 - x0) * (i + 1) / stripes;
		const Tint c = i % 2 == 0 ? colour : look::WHITE;
		this->Polygon({p(a, low, out), p(b, low, out), p(b, high, .05), p(a, high, .05)}, {Plaster, c});
		this->Polygon({p(a, low - .22, out), p(b, low - .22, out), p(b, low, out), p(a, low, out)}, {Plaster, c});
		if (this->Far()) continue;
		this->Polygon({p(b, low - .01, out - .02), p(a, low - .01, out - .02), p(a, high - .02, .05), p(b, high - .02, .05)}, {Plaster, c * .7});
	}
}

/* ---- Plants. ---- */

void Builder::Leaf(P3 at, P3 d, double half, Tint tint, double lean)
{
	const P3 e = Unit(d + P3{this->Bell(lean), this->Bell(lean), this->Bell(lean)}), u = Unit(Cross(e, P3{this->Bell(1), this->Bell(1), this->Bell(1) + .01})) * half, v = Cross(e, u);
	const double k = this->dice.Between(.8, 1);
	const P3 p[] = {at - u - v, at + u - v, at + u + v, at - u + v}, n[] = {d, d, d, d};
	static constexpr Vec2 UV[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
	this->Polygon(p, {Leaves, tint * k}, UV, n);
}

void Builder::Flower(P3 at, P3 d, double r, Tint colour)
{
	const P3 u = Unit(Cross(d, std::abs(d.z) < .9 ? UP : RIGHT)), v = Cross(d, u);
	P3 p[5];
	for (int i = 0; i < 5; i++) p[i] = at + u * (r * std::cos(2 * PI * i / 5)) + v * (r * std::sin(2 * PI * i / 5));
	this->Polygon(p, {Paint, colour});
}

void Builder::Bush(P3 at, double size, bool blossom)
{
	if (this->Far()) return;
	const Tint c = this->Any(look::BLOSSOMS);
	auto way = [&] { return Unit(P3{this->Bell(1), this->Bell(1), std::abs(this->Bell(1)) + .02}); };
	if (!this->Near()) {
		this->Ball(at + UP * (.4 * size), {.8 * size, .8 * size, .75 * size}, 5, {Foliage, {.9, .95, .85}});
		return;
	}
	for (int i = 0; i < 26; i++) { const P3 d = way(); this->Leaf(at + P3{d.x * .55, d.y * .55, d.z * .8 + .1} * size, d, .38 * size, {.85, .95, .8}); }
	for (int i = 0; i < (blossom ? 14 : 0); i++) { const P3 d = way(); this->Flower(at + P3{d.x * .75, d.y * .75, d.z + .15} * size, d, .08, c); }
}

void Builder::Tree(P3 foot, double size, bool slim)
{
	struct Lobe { P3 at; double r; };
	std::vector<Lobe> lobes{{{0, 0, slim ? 7.0 : 6.2}, slim ? 1.7 : 2.3}};
	for (int i = 0; i < 5; i++) {
		const double a = i * 2 * PI / 5 + this->dice.Between(-.3, .3), d = slim ? this->dice.Between(.7, 1) : this->dice.Between(1.5, 1.9);
		lobes.push_back({{std::cos(a) * d, std::sin(a) * d, slim ? this->dice.Between(3.6, 6) : this->dice.Between(4.3, 5.6)}, slim ? this->dice.Between(1.2, 1.5) : this->dice.Between(1.45, 1.85)});
	}
	const double tone = this->dice.Between(.88, 1);
	const Tint tint = slim ? Tint{.86, .94, tone * .85} : Tint{tone, 1, tone * .9};
	const P3 middle{0, 0, 5.2};
	if (!this->Far()) {
		this->Cylinder(foot - UP * (.6 * size), foot + UP * (2.4 * size), .26 * size, .17 * size, this->Near() ? 8 : 5, {Bark, {}}, false);
		this->Cylinder(foot + UP * (2.3 * size), foot + UP * (6 * size), .17 * size, .05 * size, this->Near() ? 6 : 4, {Bark, {}}, false);
		if (this->Near()) for (size_t i = 1; i < lobes.size(); i++) this->Cylinder(foot + UP * (2.1 * size), foot + lobes[i].at * size, .11 * size, .04 * size, 5, {Bark, {}}, false);
	} else {
		this->Ball(foot + middle * size, P3{2.6, 2.6, 2.4} * size, 5, {Foliage, tint});
		return;
	}
	const int count = this->Near() ? 34 : 9;
	const double card = this->Near() ? 1.5 : 2.5;
	static constexpr Vec2 UV[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
	for (const Lobe &l : lobes) {
		for (int i = 0; i < count; i++) {
			const P3 d = Unit(P3{this->Bell(1), this->Bell(1), this->Bell(1) + .15}), at = l.at + d * (l.r * this->dice.Between(.72, 1));
			const P3 w = Unit(d * .55 + P3{this->Bell(.6), this->Bell(.6), this->Bell(.6)}), u = Unit(Cross(w, P3{this->Bell(1), this->Bell(1), this->Bell(1) + .01})), v = Cross(w, u);
			const double e = card * this->dice.Between(.42, .58);
			P3 p[] = {at - u * e - v * e, at + u * e - v * e, at + u * e + v * e, at - u * e + v * e}, n[4];
			for (int k = 0; k < 4; k++) {
				n[k] = Unit(Unit(p[k] - middle) * .8 + d * .4); // Round light over the whole crown.
				p[k] = foot + p[k] * size;
			}
			const double light = .62 + .38 * std::min(1.0, Length(at - middle) / 3.2) * (at.z > 4.6 ? 1 : .75);
			this->Polygon(p, {Leaves, tint * light}, UV, n);
		}
	}
}

void Builder::Climber(const Place &place, P3 o, P3 u, double width, double height, const Openings &openings)
{
	if (this->Far()) return;
	const P3 n = OutOf(u);
	const bool blossom = this->dice.Next() < .55;
	const Tint colour = this->Any(look::BLOSSOMS);
	const double x0 = this->dice.Next() < .5 ? .25 : width - .25, step = this->Near() ? .3 : .6;
	const P3 root = o + u * x0;
	const double ground = std::min(0.0, place.Ground(root.x, root.y));
	auto free = [&](double x, double z) {
		if (x < .05 || x > width - .05 || z > height - .1) return false;
		return std::none_of(openings.begin(), openings.end(), [&](const Opening &w) { return x > w.x - .22 && x < w.Right() + .22 && z > w.z - .3 && z < w.Top() + .22; });
	};
	const size_t strands = 7 + this->dice.Pick(5);
	for (size_t i = 0; i < strands; i++) {
		double x = x0, z = ground, angle = this->dice.Between(1.1, 2);
		const int steps = static_cast<int>((this->dice.Between(3.5, 7.5) - ground) / step);
		for (int k = 0; k < steps; k++) {
			angle = std::clamp(angle + this->Bell(.3), .25, 2.9);
			const double nx = x + std::cos(angle) * step, nz = z + std::sin(angle) * step;
			if (!free(nx, nz)) { angle = PI - angle; continue; }
			x = nx;
			z = nz;
			const P3 at = o + u * x + UP * z + n * this->dice.Between(.04, .14);
			this->Leaf(at, Unit(n + UP * .25), step * this->dice.Between(.75, 1.15), {.80, .92, .78}, .3);
			if (!blossom || !this->Near() || z < .8 || this->dice.Next() < .5) continue;
			for (int j = 0; j < 2; j++) this->Flower(at + n * .1 + u * this->dice.Between(-.2, .2) + UP * this->dice.Between(-.2, .2), Unit(n + UP * .4), this->dice.Between(.05, .085), colour);
		}
	}
}

Openings Row(int count, double width, double z, double w, double h, Opening like, double start)
{
	Openings all;
	like.z = z;
	like.width = w;
	like.height = h;
	for (int i = 0; i < count; i++) {
		like.x = start + width * (i + .5) / count - w / 2;
		all.push_back(like);
	}
	return all;
}

Openings operator+(Openings a, const Openings &b)
{
	a.insert(a.end(), b.begin(), b.end());
	return a;
}

} // namespace rf::art
