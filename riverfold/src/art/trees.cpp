/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file trees.cpp Rules for each kind of tree. Crowns are solid clumps, with loose leaves around them when seen from nearby. */

#include "trees.h"

namespace rf::art {

using enum Material;

namespace {

constexpr Tint BARK{.92, .84, .74}, RED{.90, .25, .22}, WHITE = look::WHITE;

/** One clump of leaves. */
struct Clump {
	P3 at, radius;
};

class Grower {
public:
	Grower(Builder &b, int shape) : b(b), shape(shape), plan(static_cast<uint64_t>(shape + 1) * 0xD6E8FEB86659FD93ull | 1) {}

	void Grow(int kind);

private:
	Builder &b;
	const int shape;
	Dice plan; ///< For what has to be the same in each detail.

	double Vary(double low, double high) { return this->plan.Between(low, high); }
	int Round(int near, int middle, int far) const { return b.Near() ? near : b.Far() ? far : middle; }

	void Lump(const Clump &c, int sides, int rows, Finish f, P3 middle, double bumps = .1);
	void Leaves(const Clump &c, int count, double size, Tint tint, P3 middle, double loose);
	void Crown(const std::vector<Clump> &clumps, const Clump &whole, Tint tint, int leaves = 16, double size = 1.25);
	void Trunk(P3 top, double low, double high, Finish f = {Bark, BARK});
	void Skirt(double z, double drop, double radius, int points, Tint tint);
	void Berries(const Clump &whole, int count, double size, Tint tint);

	void Willow();
	void Broadleaf();
	void Poplar();
	void Pine();
	void Spruce();
	void Palm();
	void Rainforest();
	void Cactus();
	void Fruit();
	void Rubber();
	void SugarStick();
	void Lollipop();
	void Candyfloss();
};

/** Rough ball. Its light is that of the whole crown, so that clumps melt together. */
void Grower::Lump(const Clump &c, int sides, int rows, Finish f, P3 middle, double bumps)
{
	const double turn = c.at.x * 3 + c.at.z, reach = c.at.z + c.radius.z;
	auto at = [&](int row, int i) {
		const double up = PI * row / rows - PI / 2, a = 2 * PI * (i % sides + (row % 2) * .5) / sides + turn;
		const double bump = row == 0 || row == rows ? 1 : 1 + bumps * std::sin(a * 3 + row * 2.1 + c.at.y * 5);
		return c.at + P3{c.radius.x * std::cos(up) * std::cos(a) * bump, c.radius.y * std::cos(up) * std::sin(a) * bump, c.radius.z * std::sin(up)};
	};
	auto face = [&](P3 p, P3 q, P3 r) {
		const P3 t[] = {p, q, r};
		P3 n[3];
		for (int k = 0; k < 3; k++) n[k] = Unit(Unit(t[k] - middle) * .5 + Unit(t[k] - c.at) * .6);
		const double z = (p.z + q.z + r.z) / 3, light = .74 + .26 * std::clamp((z - c.at.z + c.radius.z) / (reach - c.at.z + c.radius.z), 0.0, 1.0);
		b.Polygon(t, {f.material, f.tint * light}, nullptr, n);
	};
	for (int row = 0; row < rows; row++) {
		for (int i = 0; i < sides; i++) {
			const int j = i + row % 2; // Rows are half a step apart.
			if (row + 1 < rows) face(at(row, i), at(row + 1, j), at(row + 1, row % 2 == 0 ? (i + sides - 1) % sides : i));
			if (row > 0) face(at(row, i), at(row, i + 1), row + 1 == rows ? c.at + UP * c.radius.z : at(row + 1, row % 2 == 0 ? i : i + 1));
		}
	}
}

void Grower::Leaves(const Clump &c, int count, double size, Tint tint, P3 middle, double loose)
{
	static constexpr Vec2 UV[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
	for (int i = 0; i < count; i++) {
		/* Spread evenly over the clump, so that no bare place is left. */
		const double up = .98 - 1.92 * (i + .5) / count, turn = i * 2.39996 + c.at.x * 5, flat = std::sqrt(1 - up * up);
		P3 d{flat * std::cos(turn), flat * std::sin(turn), up};
		d = d + P3{0, 0, b.Bell(.12)};
		d = d + P3{0, b.Bell(.12), 0};
		d = Unit(d + P3{b.Bell(.12), 0, 0});
		if (b.snow && d.z > .2) continue; // Snow covers them.
		const P3 at = c.at + P3{d.x * c.radius.x, d.y * c.radius.y, d.z * c.radius.z} * b.dice.Between(.96, 1.08);
		const P3 w = Unit(d * .7 + P3{b.Bell(loose), b.Bell(loose), b.Bell(loose)}), u = Unit(Cross(w, P3{b.Bell(1), b.Bell(1), b.Bell(1) + .01})), v = Cross(w, u);
		const double e = size * b.dice.Between(.50, .68);
		const P3 p[] = {at - u * e - v * e, at + u * e - v * e, at + u * e + v * e, at - u * e + v * e};
		P3 n[4];
		for (int k = 0; k < 4; k++) n[k] = Unit(Unit(p[k] - middle) * .8 + d * .4);
		b.Polygon(p, {Material::Leaves, tint * (.88 + .20 * std::clamp(d.z + .4, 0.0, 1.0)) }, UV, n);
	}
}

/** @param whole Shape of the crown from far away. */
void Grower::Crown(const std::vector<Clump> &clumps, const Clump &whole, Tint tint, int leaves, double size)
{
	if (b.Far()) {
		this->Lump(whole, 5, 3, {Foliage, tint}, whole.at, .06);
		return;
	}
	for (const Clump &c : clumps) {
		const Clump core{c.at, c.radius * (b.Near() ? .70 : 1.04)};
		this->Lump(core, b.Near() ? 7 : 5, b.Near() ? 4 : 3, {Foliage, tint * (b.Near() ? .74 : 1)}, whole.at, .1);
		if (!b.Near()) continue;
		/* A dark layer flat against the core hides it from close by, also from below. */
		this->Leaves({c.at, c.radius * .80}, leaves, size * 1.35, tint * .92, whole.at, .10);
		this->Leaves(c, leaves * 5 / 4, size, tint, whole.at, .32);
	}
}

void Grower::Trunk(P3 top, double low, double high, Finish f)
{
	const int sides = this->Round(8, 4, 3);
	const P3 bend{top.x * .35, top.y * .35, top.z * .5};
	if (b.Near()) { // Wider at the ground, with a small bend.
		b.Cylinder({0, 0, -.8}, {0, 0, .1}, low * 1.7, low * 1.45, sides, f, false);
		b.Cylinder({0, 0, .1}, {0, 0, .7}, low * 1.45, low, sides, f, false);
		b.Cylinder({0, 0, .7}, bend, low, (low + high) / 2, sides, f, false);
		b.Cylinder(bend, top, (low + high) / 2, high, sides, f, false);
	} else {
		b.Cylinder({0, 0, -.8}, top, low * 1.15, high, sides, f, false);
	}
}

/** Branches of a conifer: a star that hangs down at its points. */
void Grower::Skirt(double z, double drop, double radius, int points, Tint tint)
{
	const double turn = this->Vary(0, 6);
	const P3 top{0, 0, z};
	auto at = [&](int i) {
		const bool tip = i % 2 == 0;
		const double a = turn + PI * i / points, r = radius * (tip ? 1 + .12 * std::sin(i * 5.3 + turn) : .66);
		return P3{r * std::cos(a), r * std::sin(a), z - drop * (tip ? 1 : .80)};
	};
	const P3 middle{0, 0, z - drop * 1.4};
	for (int i = 0; i < 2 * points; i++) {
		const P3 p[] = {top, at(i), at(i + 1)}, n[] = {UP, Unit(p[1] - middle), Unit(p[2] - middle)};
		b.Polygon(p, b.snow ? Finish{Plaster, {.97, .98, 1}} : Finish{Foliage, tint * (i % 2 == 0 ? 1.0 : .93)}, nullptr, n);
		if (b.Far()) continue;
		b.Polygon({at(i + 1), at(i), {0, 0, z - drop * .55}}, {Foliage, tint * .55}); // Below.
	}
}

void Grower::Berries(const Clump &whole, int count, double size, Tint tint)
{
	if (!b.Near()) return;
	for (int i = 0; i < count; i++) {
		const double a = i * 2.4, up = b.dice.Between(-.75, .45), flat = std::sqrt(1 - up * up);
		const P3 d{flat * std::cos(a), flat * std::sin(a), up};
		this->Lump({whole.at + P3{d.x * whole.radius.x, d.y * whole.radius.y, d.z * whole.radius.z} * 1.04, P3{1, 1, 1} * size}, 5, 2, {Paint, tint}, whole.at, 0);
	}
}

/* ---- Kinds. ---- */

void Grower::Willow()
{
	/* A thick trunk and curtains of leaves that hang down. */
	const Tint tint{.92, 1, this->Vary(.62, .75)};
	const double high = this->Vary(5.8, 6.6);
	this->Trunk({this->Vary(-.3, .3), 0, high - 1}, .48, .3);
	const Clump whole{{0, 0, high - 1.2}, {3.3, 3.3, 2.9}};
	std::vector<Clump> clumps{{{0, 0, high}, {2.4, 2.4, 1.6}}};
	const int curtains = 7;
	for (int i = 0; i < curtains; i++) {
		const double a = 2 * PI * (i + this->Vary(-.15, .15)) / curtains, r = this->Vary(1.9, 2.4), drop = this->Vary(1.9, 2.5);
		clumps.push_back({{r * std::cos(a), r * std::sin(a), high - .3 - drop * .5}, {1.05, 1.05, drop}});
	}
	this->Crown(clumps, whole, tint, 13, 1.1);
}

void Grower::Broadleaf()
{
	const double wide = this->shape % 3 == 1 ? 1.15 : 1, tall = this->shape % 3 == 2 ? 1.12 : 1;
	Tint tint{this->Vary(.80, .95), 1, this->Vary(.70, .88)};
	if (this->shape == 4) tint = {1, .90, .55}; // Turning yellow.
	this->Trunk({this->Vary(-.3, .3), this->Vary(-.3, .3), 4.4 * tall}, .34, .2);
	std::vector<Clump> clumps{{{this->Vary(-.3, .3), this->Vary(-.3, .3), 7.4 * tall}, P3{2.1, 2.1, 1.9} * this->Vary(.95, 1.1)}};
	const int count = 4 + this->shape % 2;
	const double start = this->Vary(0, 6);
	for (int i = 0; i < count; i++) {
		const double a = start + 2 * PI * (i + this->Vary(-.2, .2)) / count, r = this->Vary(1.6, 2.1) * wide, s = this->Vary(1.6, 2.0);
		const P3 at{r * std::cos(a), r * std::sin(a), this->Vary(4.7, 6.1) * tall};
		clumps.push_back({at, {s, s, s * .88}});
		if (b.Near()) b.Cylinder({0, 0, 2.6 + .3 * i}, at - UP * .4, .13, .06, 5, {Bark, BARK}, false);
	}
	const Clump whole{{0, 0, 6.0 * tall}, {3.2 * wide, 3.2 * wide, 3.1 * tall}};
	this->Crown(clumps, whole, tint, 17, 1.35);
	if (this->shape == 5) this->Berries({whole.at, whole.radius * .98}, 26, .16, {.99, .82, .84}); // Blossom.
}

void Grower::Poplar()
{
	const Tint tint{this->Vary(.82, .92), 1, this->Vary(.66, .80)};
	const double high = this->Vary(10.5, 12);
	this->Trunk({0, 0, 3.6}, .26, .16);
	std::vector<Clump> clumps;
	for (int i = 0; i < 4; i++) {
		const double t = i / 3.0, r = 1.25 - .62 * t * t;
		clumps.push_back({{this->Vary(-.2, .2), this->Vary(-.2, .2), 3.2 + (high - 4.9) * t}, {r, r, 2.0 - .3 * t}});
	}
	this->Crown(clumps, {{0, 0, high * .56}, {1.35, 1.35, high * .46}}, tint, 14, .95);
}

void Grower::Pine()
{
	/* A bare red trunk with flat clumps on top. */
	const Tint tint{.52, .74, this->Vary(.56, .66)};
	const double high = this->Vary(8.6, 10.2), lean = this->Vary(-.7, .7);
	this->Trunk({lean, 0, high - 1}, .28, .12, {Bark, {1, .70, .52}});
	std::vector<Clump> clumps{{{lean, 0, high - .3}, {1.6, 1.6, 1.0}}};
	const int count = 5;
	for (int i = 0; i < count; i++) {
		const double a = 2.4 * i + this->Vary(-.3, .3), r = this->Vary(1.2, 1.8), z = high - 1.1 - i * .62, s = this->Vary(1.1, 1.45);
		const P3 at{lean * z / high + r * std::cos(a), r * std::sin(a), z};
		clumps.push_back({at, {s, s, s * .52}});
		if (b.Near()) b.Cylinder({lean * z / high * .8, 0, z - .7}, at - UP * .2, .09, .04, 4, {Bark, {1, .70, .52}}, false);
	}
	this->Crown(clumps, {{lean, 0, high - 1.7}, {2.4, 2.4, 2.3}}, tint, 11, 1.0);
}

void Grower::Spruce()
{
	const Tint tint{this->Vary(.42, .54), this->Vary(.70, .78), this->Vary(.58, .70)};
	const double high = this->Vary(9.6, 11.4), wide = this->Vary(2.2, 2.7);
	b.Cylinder({0, 0, -.8}, {0, 0, b.Far() ? 1.0 : high * .5}, .30, b.Far() ? .28 : .16, this->Round(7, 4, 3), {Bark, BARK * .9}, false);
	const int layers = this->Round(8, 4, 2), points = this->Round(8, 5, 3);
	for (int i = 0; i < layers; i++) {
		const double t = static_cast<double>(i) / layers, step = (high - .9) / layers, r = wide * std::pow(1 - t, .85);
		this->Skirt(.9 + step * (i + 1) + (i + 1 < layers ? step * .55 : 0), step * (i + 1 < layers ? 1.75 : 1.2), r, points, tint * (.88 + .16 * t));
	}
}

void Grower::Palm()
{
	const Tint leaf{.78, .98, this->Vary(.50, .62)};
	const double high = this->Vary(7.2, 9.2), lean = this->Vary(.6, 1.9), turn = this->Vary(0, 6);
	auto trunk = [&](double t) { return P3{lean * t * t * std::cos(turn), lean * t * t * std::sin(turn), high * t}; };
	const int rings = this->Round(9, 3, 1), sides = this->Round(7, 4, 3);
	for (int i = 0; i < rings; i++) {
		const double t0 = static_cast<double>(i) / rings, t1 = static_cast<double>(i + 1) / rings;
		b.Cylinder(i == 0 ? P3{0, 0, -.8} : trunk(t0), trunk(t1), .30 - .13 * t0, .33 - .13 * t1, sides, {Bark, {1, .88, .70}}, false);
	}
	const P3 top = trunk(1);
	const int fronds = this->Round(11, 8, 5), parts = this->Round(4, 2, 1);
	for (int i = 0; i < fronds; i++) {
		const double a = 2 * PI * (i + .2 * std::sin(i * 7.0)) / fronds, rise = .8 + .7 * (i % 3) / 2, length = 3.3 + .4 * (i % 2);
		const P3 way{std::cos(a), std::sin(a), 0}, side{-way.y, way.x, 0};
		auto spine = [&](double t) { return top + way * (length * t) + UP * (rise * 2.2 * t - (rise * 1.3 + 2.3) * t * t); };
		auto width = [&](double t) { return t > .99 ? .03 : (b.Far() ? .75 : .52) * std::sin(PI * std::min(1.0, t * .8 + .18)); };
		for (int k = 0; k < parts; k++) {
			const double t0 = static_cast<double>(k) / parts, t1 = static_cast<double>(k + 1) / parts;
			for (double s : {-1.0, 1.0}) { // Each half hangs down from the rib.
				const P3 p = spine(t0), q = spine(t1), r = q + side * (s * width(t1)) - UP * (.22 * width(t1) / .52), u = p + side * (s * width(t0)) - UP * (.22 * width(t0) / .52);
				const Tint c = leaf * (s < 0 ? .92 : 1) * (.85 + .15 * t0);
				const P3 one[] = {p, u, r, q}, two[] = {q, r, u, p};
				b.Polygon(s < 0 ? one : two, {Foliage, c});
				b.Polygon(s < 0 ? two : one, {Foliage, c * .62});
			}
		}
	}
	if (b.Near()) for (int i = 0; i < 4; i++) this->Lump({top + P3{.27 * std::cos(i * 1.6), .27 * std::sin(i * 1.6), -.25}, {.19, .19, .21}}, 5, 3, {Paint, {.52, .36, .22}}, top, 0);
}

void Grower::Rainforest()
{
	/* High, with a flat crown and roots like walls. */
	const Tint tint{this->Vary(.56, .70), this->Vary(.86, .95), this->Vary(.55, .66)};
	const double high = this->Vary(9.6, 11.4);
	this->Trunk({this->Vary(-.3, .3), 0, high - 2}, .42, .26, {Bark, {.96, .90, .80}});
	if (b.Near()) for (int i = 0; i < 5; i++) {
		const double a = 2 * PI * i / 5;
		const P3 d{std::cos(a), std::sin(a), 0}, s{-d.y * .09, d.x * .09, 0}, foot = d * 1.25 - UP * .5, up = d * .3 + UP * 1.9, in = -UP * .5;
		b.Polygon({in + s, foot + s, up + s}, {Bark, {.96, .90, .80}});
		b.Polygon({foot - s, in - s, up - s}, {Bark, {.96, .90, .80}});
		b.Polygon({foot - s, foot + s, up + s, up - s}, {Bark, {.96, .90, .80}});
		b.Polygon({foot + s, foot - s, up - s, up + s}, {Bark, {.96, .90, .80}});
	}
	std::vector<Clump> clumps{{{0, 0, high - .4}, {2.0, 2.0, 1.15}}};
	const int count = 5 + this->shape % 2;
	for (int i = 0; i < count; i++) {
		const double a = 2 * PI * (i + this->Vary(-.2, .2)) / count, r = this->Vary(1.9, 2.5), s = this->Vary(1.35, 1.8);
		const P3 at{r * std::cos(a), r * std::sin(a), high - this->Vary(1.0, 2.0)};
		clumps.push_back({at, {s, s, s * .62}});
		if (!b.Near()) continue;
		b.Cylinder({0, 0, high - 4}, at - UP * .3, .15, .07, 5, {Bark, {.96, .90, .80}}, false);
		if (i % 2 == 0) b.Cylinder(at + P3{.3, .2, -.5}, at + P3{.35, .25, -3.2 - .5 * i}, .035, .02, 3, {Foliage, tint * .8}, false); // Liana.
	}
	this->Crown(clumps, {{0, 0, high - 1.2}, {3.5, 3.5, 1.9}}, tint, 14, 1.2);
	if (this->shape == 5) this->Berries({{0, 0, high - 1.0}, {3.4, 3.4, 1.7}}, 16, .17, {.98, .50, .40});
}

void Grower::Cactus()
{
	const Tint green{.42, .66, .40};
	const int sides = this->Round(9, 6, 3);
	const double high = this->Vary(3.6, 5.2);
	auto stem = [&](P3 foot, double tall, double r) {
		b.Cylinder(foot, foot + UP * tall, r, r * .92, sides, {Paint, green}, b.Far());
		if (b.Far()) return;
		this->Lump({foot + UP * tall, {r * .93, r * .93, r * .9}}, sides, this->Round(4, 2, 2), {Paint, green}, foot + UP * tall, 0);
		if (!b.Near()) return;
		for (int i = 0; i < sides; i++) { // Ribs.
			const double a = 2 * PI * (i + .5) / sides;
			const P3 d{r * std::cos(a), r * std::sin(a), 0};
			b.Beam(foot + d, foot + d * .92 + UP * tall, .07, .07, {Paint, green * 1.22});
		}
	};
	stem({0, 0, -.8}, high + .8, .36);
	const int arms = 2 + this->shape % 2;
	const double turn = this->Vary(0, 6);
	for (int i = 0; i < arms; i++) {
		const double a = turn + i * 2.5, z = this->Vary(1.2, 2.3), tall = this->Vary(.9, 1.8);
		const P3 d{std::cos(a), std::sin(a), 0}, elbow = d * .95 + UP * z;
		b.Cylinder(UP * (z - .1), elbow, .20, .20, sides, {Paint, green}, false);
		if (!b.Far()) this->Lump({elbow, {.23, .23, .23}}, sides, this->Round(4, 2, 2), {Paint, green}, elbow, 0);
		stem(elbow, tall, .21);
		if (b.Near() && this->shape % 2 == 0) for (int k = 0; k < 4; k++) b.Flower(elbow + UP * (tall + .2) + P3{.09 * std::cos(k * 1.6), .09 * std::sin(k * 1.6), 0}, Unit({std::cos(k * 1.6), std::sin(k * 1.6), 1.2}), .12, {.98, .45, .55});
	}
	if (b.Near()) for (int i = 0; i < 3; i++) this->Lump({{.65 * std::cos(turn + i * 1.9), .65 * std::sin(turn + i * 1.9), .02}, {.2, .17, .13}}, 5, 3, {Plaster, {.90, .78, .60}}, {}, .1);
}

void Grower::Fruit()
{
	const Tint tint{this->Vary(.78, .88), 1, this->Vary(.62, .72)};
	this->Trunk({this->Vary(-.2, .2), 0, 2.3}, .2, .14);
	std::vector<Clump> clumps{{{0, 0, 4.2}, {1.5, 1.5, 1.25}}};
	for (int i = 0; i < 4; i++) {
		const double a = PI / 2 * i + this->Vary(-.3, .3), s = this->Vary(1.1, 1.3);
		clumps.push_back({{1.05 * std::cos(a), 1.05 * std::sin(a), this->Vary(3.0, 3.5)}, {s, s, s * .85}});
	}
	const Clump whole{{0, 0, 3.6}, {2.2, 2.2, 1.8}};
	this->Crown(clumps, whole, tint, 13, .95);
	this->Berries(whole, 20, .17, this->shape % 2 == 0 ? Tint{.99, .58, .15} : Tint{.95, .75, .20});
}

void Grower::Rubber()
{
	const Tint tint{this->Vary(.72, .82), 1, this->Vary(.62, .72)};
	const double high = this->Vary(8.6, 9.8);
	this->Trunk({this->Vary(-.3, .3), 0, high - 2.4}, .2, .12, {Plaster, {.86, .80, .70}});
	std::vector<Clump> clumps{{{0, 0, high - .8}, {1.3, 1.3, 1.1}}};
	for (int i = 0; i < 3; i++) {
		const double a = 2 * PI * i / 3 + this->Vary(-.3, .3);
		clumps.push_back({{1.0 * std::cos(a), 1.0 * std::sin(a), high - this->Vary(1.8, 2.4)}, {1.15, 1.15, .95}});
	}
	this->Crown(clumps, {{0, 0, high - 1.6}, {1.9, 1.9, 1.9}}, tint, 14, .95);
	if (!b.Near()) return;
	for (int i = 0; i < 6; i++) { // The cut in the bark, and the cup below it.
		auto at = [](int k) { const double a = -2.6 + k * .32; return P3{.225 * std::cos(a), .225 * std::sin(a), 1.75 - k * .09}; };
		b.Beam(at(i), at(i + 1), .03, .05, {Paint, {.50, .32, .20}});
	}
	const double a = -2.6 + 6 * .32;
	b.Turned({.30 * std::cos(a), .30 * std::sin(a), 1.0}, {{.06, 0}, {.12, .16}, {.10, .16}, {0, .12}}, 6, {Paint, WHITE});
}

void Grower::SugarStick()
{
	const Tint c[] = {RED, {.30, .66, .42}, {.96, .52, .70}};
	const double high = this->Vary(5.6, 7.4), hook = this->Vary(.95, 1.25);
	const int sides = this->Round(10, 6, 4), straight = this->Round(10, 6, 2), bent = this->Round(8, 4, 2);
	auto at = [&](int i) {
		if (i <= straight) return P3{0, 0, i == 0 ? -.8 : high * i / straight};
		const double a = PI * 1.1 * (i - straight) / bent;
		return P3{hook - hook * std::cos(a), 0, high + hook * std::sin(a)};
	};
	for (int i = 0; i < straight + bent; i++) b.Cylinder(at(i), at(i + 1), .32, .32, sides, {Paint, i % 2 == 0 ? c[this->shape % 3] : WHITE}, i + 1 == straight + bent);
}

void Grower::Lollipop()
{
	const Tint c[] = {RED, {.98, .62, .20}, {.25, .55, .85}, {.42, .74, .38}, {.95, .50, .75}, {.60, .42, .80}};
	const double stick = this->Vary(4.2, 5.6), r = this->Vary(1.7, 2.1), turn = this->Vary(0, 3);
	const P3 n{std::cos(turn), std::sin(turn), 0}, m{0, 0, stick + r * .92};
	const int sides = this->Round(20, 10, 6);
	b.Cylinder({0, 0, -.8}, {0, 0, stick}, .14, .14, this->Round(8, 4, 3), {Paint, WHITE}, false);
	for (double s : {-1.0, 1.0}) {
		b.Cylinder(m, m + n * (s * .28), r, r * .96, sides, {Paint, c[this->shape]});
		if (b.Far()) continue;
		for (int k = 1; k < 4; k++) b.Cylinder(m + n * (s * .2), m + n * (s * (.28 + k * .04)), r * (1 - k * .25), r * (.96 - k * .25), sides, {Paint, k % 2 == 1 ? WHITE : c[this->shape]});
	}
	if (b.Near() && this->shape % 2 == 0) for (double s : {-1.0, 1.0}) { // Bow on the stick.
		const P3 k{0, 0, stick - .5}, u{-n.y, n.x, 0};
		this->Lump({k + u * (s * .38), {.36, .36, .22}}, 6, 3, {Paint, c[(this->shape + 1) % 6]}, k, 0);
	}
}

void Grower::Candyfloss()
{
	const Tint c[] = {{.99, .72, .82}, {.70, .86, .97}, {.99, .80, .86}, {.86, .78, .96}, {.99, .72, .82}, {.76, .92, .86}};
	const Tint tint = c[this->shape];
	b.Cylinder({0, 0, -.8}, {0, 0, 3.6}, .10, .52, this->Round(10, 5, 3), {Plaster, {.98, .90, .72}}, false);
	const Clump whole{{0, 0, 5.7}, {2.5, 2.5, 2.6}};
	if (b.Far()) return this->Lump(whole, 5, 3, {Plaster, tint}, whole.at, .05);
	std::vector<Clump> clumps{{{0, 0, 7.1}, {1.5, 1.5, 1.3}}, {{0, 0, 4.4}, {1.5, 1.5, 1.1}}};
	for (int i = 0; i < 6; i++) {
		const double a = 2 * PI * i / 6 + this->Vary(-.2, .2), s = this->Vary(1.2, 1.5);
		clumps.push_back({{1.25 * std::cos(a), 1.25 * std::sin(a), this->Vary(5.0, 6.4)}, {s, s, s * .92}});
	}
	for (const Clump &k : clumps) this->Lump(k, this->Round(9, 5, 5), this->Round(6, 3, 3), {Plaster, tint}, whole.at, .05);
}

void Grower::Grow(int kind)
{
	switch (kind) {
		case 0: this->Willow(); break;
		case 2: this->Poplar(); break;
		case 3: this->Pine(); break;
		case 4: this->Spruce(); break;
		case 5: this->Palm(); break;
		case 6: this->Rainforest(); break;
		case 7: this->Cactus(); break;
		case 8: this->Fruit(); break;
		case 9: this->Rubber(); break;
		case 10: this->SugarStick(); break;
		case 11: this->Lollipop(); break;
		case 12: this->Candyfloss(); break;
		default: this->Broadleaf(); break;
	}
}

} // namespace

Model BuildTree(int kind, int shape, Detail detail, bool snow)
{
	shape = (shape % TREE_SHAPES + TREE_SHAPES) % TREE_SHAPES;
	Builder b(detail, static_cast<uint64_t>(kind * TREE_SHAPES + shape + 1));
	b.snow = snow;
	Grower(b, shape).Grow(kind);
	return std::move(b.model);
}

} // namespace rf::art
