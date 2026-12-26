/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file buildings.cpp Rules for each kind of building in the table HOUSES of src/sim/town.cpp. */

#include "houses.h"

#include "sim/world.h"

namespace rf::art {

using enum Material;

namespace {

constexpr Tint GOLD{.95, .75, .35}, COPPER{.45, .72, .62}, GLASS_FRAME{.62, .74, .78}, RED{.85, .20, .16}, STEEL{.72, .76, .78}, TURF{.80, .95, .70}, WATER{.45, .74, .86};
constexpr Tint SHOPS[] = {{.10, .36, .40}, {.80, .30, .22}, {.96, .72, .30}, {.36, .45, .66}, {.45, .60, .40}};
constexpr Tint TOYS[] = {{.90, .25, .22}, {.25, .50, .85}, {.98, .80, .25}, {.35, .70, .38}, {.95, .55, .75}, {.97, .55, .22}};

enum class Glazing { Sash, Modern, Bands, Curtain, Round };
enum class Crown { Parapet, Mansard, Hip, Garden, Stepped, None };
enum class Street { Homes, Shops, Lobby, Arcade };
enum class Balcony { None, Round, Square, French };

/** One volume of a large building. */
struct Volume {
	P3 low, high;
	Finish wall{BrickRed, {}};
	Finish foot{Stone, {}};    ///< Ground floor.
	Glazing glazing = Glazing::Sash;
	Crown crown = Crown::Parapet;
	Street street = Street::Homes;
	Balcony balcony = Balcony::None;
	double storey = 3.1, ground = 3.9;
	double bay = 2.5;          ///< Metres of wall for each window.
	Tint band = look::WHITE, frame = look::WHITE;
	bool quoins = false, cornice = true;
	Finish roof{Slate, {}};
};

/** Large building from one seed. */
class Works {
public:
	Works(Builder &b, uint64_t seed, const Place &place) : b(b), plan(seed * 0xA24BAED4963EE407ull | 1), place(place), hx(place.half_x), hy(place.half_y) {}

	Builder &b;
	Dice plan;
	const Place &place;
	const double hx, hy;

	bool Chance(double p) { return this->plan.Next() < p; }
	template <typename T, size_t N> const T &Any(const T (&list)[N]) { return list[this->plan.Pick(N)]; }
	Finish Brick() { return {this->Chance(.6) ? BrickRed : BrickBuff, {}}; }
	Finish Stucco() { return {Plaster, this->Any(look::PLASTERS)}; }

	void Add(const Volume &v);
	void Shopfronts(const Volume &v, Openings &front);
	void Signs(const Volume &v);
	void AddBalconies(const Volume &v, int bays, int floors, double base, double step);
	void FlatRoof(P3 low, P3 high, Tint edge, bool things = true);
	void RoofGarden(P3 low, P3 high, double z);
	void AddSign(P3 at, P3 u, double width, double height, Tint colour);
	void Flag(P3 at, double height);
	void Statue(P3 at, double height, bool rider);
	void Lawn(double margin);
	void Bench(P3 at, bool towards_street);

	void Church(Finish wall, Finish roof, Tint spire, bool round_top);
	void TownRow();
	void Fountain();
	void Park(bool formal);
	void Stadium(bool modern);
	void Theatre();
	void Cinema();
	void Storehouse();
	void ShoppingCentre();
	void Drum(P3 at, double radius, double low, double high, Finish wall, Tint frame, double storey, bool curtain);
	bool Toy(uint8_t type, double h);
	Openings Doors(double width, Tint colour, double height = 2.5);
};

Openings Works::Doors(double width, Tint colour, double height)
{
	Opening o;
	o.door = true;
	o.width = 1.8;
	o.x = width / 2 - .9;
	o.z = .16;
	o.height = height;
	o.leaf = o.frame = colour;
	o.deep = .3;
	o.light = .6;
	return {o};
}

void Works::AddSign(P3 at, P3 u, double width, double height, Tint colour)
{
	b.Box({-width / 2, 0, 0}, {width / 2, .14, height}, {Paint, colour}, b.Far() ? "btdlr" : "b", at, u);
	if (!b.Near()) return;
	/* Letters of a language that nobody needs to translate. */
	const int count = static_cast<int>((width - .5) / (height * .62));
	for (int i = 0; i < count; i++) {
		const double x = -width / 2 + .25 + (width - .5) * (i + .2) / count, w = (width - .5) / count * .55;
		if (this->plan.Next() < .15) continue;
		b.Box({x, .14, height * .28}, {x + w, .17, height * this->b.dice.Between(.62, .76)}, {Paint, look::WHITE}, "b", at, u);
	}
}

void Works::Flag(P3 at, double height)
{
	if (b.Far()) return;
	b.Cylinder(at, at + UP * height, .05, .03, 6, {Paint, look::WHITE});
	const Tint c = this->Any(look::PAINTS);
	P3 a = at + UP * (height - .1);
	for (int i = 0; i < 4; i++) {
		const P3 e = a + P3{.32, .10 * (i % 2 == 0 ? 1 : -1), -.03};
		b.Polygon({a - UP * .75, e - UP * .75, e, a}, {Plaster, i % 2 == 0 ? c : look::WHITE});
		b.Polygon({a + AWAY * .01, e + AWAY * .01, e - UP * .75 + AWAY * .01, a - UP * .75 + AWAY * .01}, {Plaster, i % 2 == 0 ? c : look::WHITE});
		a = e;
	}
}

void Works::Bench(P3 at, bool towards)
{
	if (!b.Near()) return;
	const double s = towards ? 1 : -1;
	auto box = [&](P3 p, P3 q, Tint c) {
		p.y *= s; q.y *= s;
		if (p.y > q.y) std::swap(p.y, q.y);
		b.Block(at + p, at + q, {Paint, c});
	};
	for (double y : {-.2, .02}) box({-.8, y, .42}, {.8, y + .18, .48}, look::TIMBERS[2]);
	for (double z : {.62, .80}) box({-.8, .24, z}, {.8, .28, z + .12}, look::TIMBERS[2]);
	for (double x : {-.65, .65}) {
		box({x - .03, -.16, -.1}, {x + .03, .2, .42}, look::DARK);
		box({x - .035, .2, 0}, {x + .035, .3, .95}, look::DARK);
	}
}

void Works::RoofGarden(P3 low, P3 high, double z)
{
	b.Block({low.x + .5, low.y + .5, z}, {high.x - .5, high.y - .5, z + .12}, {Material::Lawn, TURF}, "d");
	const double area = (high.x - low.x) * (high.y - low.y);
	for (int i = 0; i < std::min(7, static_cast<int>(area / 14)); i++) {
		const P3 at{this->plan.Between(low.x + 1.3, high.x - 1.3), this->plan.Between(low.y + 1.3, high.y - 1.3), z + .1};
		if (i % 3 == 2) b.Tree(at, .32); else b.Bush(at, .9);
	}
}

void Works::FlatRoof(P3 low, P3 high, Tint edge, bool things)
{
	const double z = high.z + .03; // Above the ledge.
	b.Block({low.x + .2, low.y + .2, z - .5}, {high.x - .2, high.y - .2, z}, {Concrete, {.86, .84, .80}}, "dfblr");
	const double e = .10 * look::TRIM;
	if (b.Far()) return;
	/* Low wall around it. */
	const Finish f{Plaster, edge};
	b.Block({low.x - e, low.y - e, z - .05}, {high.x + e, low.y + .28, z + .55}, f, "d");
	b.Block({low.x - e, high.y - .28, z - .05}, {high.x + e, high.y + e, z + .55}, f, "d");
	b.Block({low.x - e, low.y + .28, z - .05}, {low.x + .28, high.y - .28, z + .55}, f, "dfb");
	b.Block({high.x - .28, low.y + .28, z - .05}, {high.x + e, high.y - .28, z + .55}, f, "dfb");
	if (!things) return;
	const double w = high.x - low.x, d = high.y - low.y;
	if (w < 5 || d < 5) return;
	const size_t kind = this->plan.Pick(4);
	const double x = this->plan.Between(low.x + 2, high.x - 3.8), y = this->plan.Between((low.y + high.y) / 2, high.y - 3);
	if (kind == 0) {
		this->RoofGarden(low, high, z);
	} else {
		b.Block({x, y, z}, {x + 2.4, y + 2, z + 2}, {Plaster, edge}, "d");
		b.Block({x - .15, y - .15, z + 2}, {x + 2.55, y + 2.15, z + 2.14}, {Concrete, {}});
	}
	if (!b.Near()) return;
	if (kind == 1) { // Water tank on legs.
		const P3 t{low.x + 2, low.y + 2.2, z};
		for (double a : {-.6, .6}) for (double c : {-.6, .6}) b.Beam(t + P3{a, c, 0}, t + P3{a, c, 1.1}, .1, .1, {Paint, look::TIMBERS[1]});
		b.Cylinder(t + UP * 1.1, t + UP * 2.7, .95, .9, 10, {Boards, look::TIMBERS[2]});
		b.Cylinder(t + UP * 2.7, t + UP * 3.3, 1.05, .05, 10, {Paint, look::DARK});
	} else if (kind == 2) { // Chairs and parasols.
		for (int i = 0; i < 2; i++) {
			const P3 t{low.x + 2 + i * 2.6, low.y + 1.8, z};
			b.Cylinder(t, t + UP * 2.1, .04, .04, 6, {Paint, look::WHITE});
			b.Cylinder(t + UP * 1.8, t + UP * 2.3, 1.1, .05, 8, {Plaster, this->Any(look::PAINTS)});
			b.Cylinder(t + UP * .68, t + UP * .74, .5, .5, 8, {Paint, look::WHITE});
		}
	}
	for (int i = 0; i < 2; i++) {
		const double u = high.x - 1.6 - i * 1.5;
		b.Block({u, low.y + 1, z}, {u + 1, low.y + 1.8, z + .8}, {Paint, STEEL}, "d");
	}
}

void Works::Shopfronts(const Volume &v, Openings &front)
{
	const double width = v.high.x - v.low.x;
	const int count = std::max(1, static_cast<int>(width / 4.6));
	const double step = (width - .5) / count;
	const size_t first = this->plan.Pick(std::size(SHOPS));
	for (int i = 0; i < count; i++) {
		const Tint c = SHOPS[(first + i) % std::size(SHOPS)];
		const double a = .45 + i * step, w = step - 1.85, high = v.ground - 1.55;
		Opening shop;
		shop.x = a;
		shop.z = .55;
		shop.width = w;
		shop.height = high;
		shop.frame = c;
		shop.columns = 3;
		shop.rows = 1;
		shop.sill = shop.head = shop.dress = false;
		shop.dark = true;
		shop.deep = .3;
		Opening door = shop;
		door.door = true;
		door.x = a + w + .2;
		door.z = .16;
		door.width = 1.1;
		door.height = high + .39;
		door.leaf = c;
		door.light = .7;
		front.push_back(shop);
		front.push_back(door);
		const P3 o{v.low.x, v.low.y, 0};
		this->AddSign(o + RIGHT * (a + (step - .4) / 2) + UP * (v.ground - .87), RIGHT, step - .3, .62, c);
		if (this->Chance(.65)) b.Awning(o, RIGHT, a, a + w, v.ground - 1.45, v.ground - .9, 1.3, c);
		if (!b.Near()) continue;
		if (this->Chance(.5)) { // Boxes with fruit.
			const Tint fruit = this->Any(look::BLOSSOMS);
			for (int k = 0; k < 2; k++) {
				const P3 p{v.low.x + a + .5 + k * .95, v.low.y - .55, 0};
				b.Block(p + P3{-.4, -.3, -.4}, p + P3{.4, .3, .5}, {Boards, look::TIMBERS[2]}, "d");
				for (int n = 0; n < 10; n++) b.Flower(p + P3{b.dice.Between(-.32, .32), b.dice.Between(-.22, .22), .54}, Unit({b.dice.Between(-.5, .5), -.4, 1}), .09, k == 0 ? fruit : look::PAINTS[3]);
			}
		} else if (this->Chance(.5)) { // Sign that hangs over the pavement.
			const P3 p = o + RIGHT * (a + step - .5) + UP * (v.ground + .35);
			b.Beam(p + UP * .5, p + UP * .5 - AWAY * 1.0, .05, .05, {Paint, look::DARK});
			b.Block(p + P3{-.04, -.95, -.2}, p + P3{.04, -.25, .42}, {Paint, c});
			b.Block(p + P3{-.05, -.8, 0}, p + P3{.05, -.4, .25}, {Paint, GOLD});
		}
	}
}

void Works::AddBalconies(const Volume &v, int bays, int floors, double base, double step)
{
	const double bay = (v.high.x - v.low.x) / bays;
	const size_t pattern = this->plan.Pick(3);
	const Tint rail = this->Chance(.5) ? look::DARK : this->Any(look::PAINTS);
	for (int k = 0; k < floors; k++) {
		for (int i = 0; i < bays; i++) {
			if (pattern == 0 ? i % 2 == 0 : pattern == 1 ? (i + k) % 2 == 0 : i != 0 && i != bays - 1) continue;
			const double x = v.low.x + bay * (i + .5), z = base + step * k, half = bay * .44, y = v.low.y;
			if (v.balcony == Balcony::French || b.Far()) {
				b.Box({x - half * .8, .02, z + .15}, {x + half * .8, .30, z + .9}, {Paint, rail}, b.Far() ? "bdtlr" : "bd", {0, y, 0}, RIGHT);
				continue;
			}
			const double out = 1.05;
			if (v.balcony == Balcony::Square) {
				b.Block({x - half, y - out, z - .02}, {x + half, y, z + .14}, {Concrete, look::WHITE}, "b");
				const P3 c[] = {{x - half + .05, y, z + .14}, {x - half + .05, y - out + .05, z + .14}, {x + half - .05, y - out + .05, z + .14}, {x + half - .05, y, z + .14}};
				for (int s = 0; s < 3; s++) b.Rail(c[s], c[s + 1], .95, rail);
				if (!b.Near()) continue;
				for (int n = 1; n < 8; n++) { const double u = x - half + 2 * half * n / 8; b.Beam({u, y - out + .05, z + .14}, {u, y - out + .05, z + 1.05}, .03, .03, {Paint, rail}); }
			} else {
				constexpr int SIDES = 6;
				auto at = [&](int s, double grow, double up) { const double a = PI * s / SIDES; return P3{x - half * grow * std::cos(a), y - out * grow * std::min(1.0, 1.25 * std::sin(a)), z + up}; };
				std::vector<P3> floor;
				for (int s = 0; s <= SIDES; s++) floor.push_back(at(s, 1, .14));
				b.Polygon(floor, {Concrete, look::WHITE});
				std::reverse(floor.begin(), floor.end());
				for (P3 &p : floor) p.z = z - .02;
				b.Polygon(floor, v.wall);
				for (int s = 0; s < SIDES; s++) {
					b.Polygon({at(s, 1, -.02), at(s + 1, 1, -.02), at(s + 1, 1, .6), at(s, 1, .6)}, v.wall);
					b.Polygon({at(s + 1, .94, .14), at(s, .94, .14), at(s, .94, .6), at(s + 1, .94, .6)}, {v.wall.material, v.wall.tint * .9});
					b.Polygon({at(s, 1, .6), at(s + 1, 1, .6), at(s + 1, .94, .6), at(s, .94, .6)}, v.wall);
					if (b.Near()) b.Beam(at(s, .97, .95), at(s + 1, .97, .95), .05, .05, {Paint, rail});
				}
			}
			if (b.Near() && this->b.dice.Next() < .4) b.FlowerBox({x, y - out - .02, z + .78}, RIGHT, half * 1.4);
			else if (b.Near() && this->b.dice.Next() < .3) b.Bush({x + half * .5, y - .45, z + .15}, .45);
		}
	}
}

void Works::Add(const Volume &v)
{
	const double width = v.high.x - v.low.x, depth = v.high.y - v.low.y;
	const bool on_ground = v.low.z < .01;
	const double from = on_ground ? v.ground : v.low.z;
	const int floors = std::max(on_ground ? 0 : 1, static_cast<int>(std::lround((v.high.z - from) / v.storey)));
	const double step = floors > 0 ? (v.high.z - from) / floors : 1;
	const int across = std::max(1, static_cast<int>(std::lround(width / v.bay))), along = std::max(1, static_cast<int>(std::lround(depth / v.bay)));

	Opening like;
	like.frame = v.frame;
	like.trim = v.band;
	auto rows = [&](int bays, double span, bool front) {
		Openings all;
		const double bay = span / bays;
		for (int k = 0; k < floors; k++) {
			Opening w = like;
			double x = std::min(1.2, bay * .55), h = step * .58, up = step * .24;
			switch (v.glazing) {
				case Glazing::Sash: w.surround = v.wall.material != Plaster; break;
				case Glazing::Round: w.arch = k == floors - 1 ? .5 : 0; w.surround = false; break;
				case Glazing::Modern: x = bay * .66; h = step * .52; up = step * .3; w.columns = 3; w.head = false; break;
				case Glazing::Bands: x = bay - .06; h = step * .5; up = step * .32; w.rows = 1; w.sill = w.head = w.dress = false; break;
				case Glazing::Curtain: x = bay - .04; h = step - .30; up = .22; w.rows = 1; w.columns = 1; w.sill = w.head = w.dress = false; w.deep = .06; break;
			}
			if (b.Far() && bays > 4) { // Two windows become one.
				all = all + Row(bays / 2, span, from + step * k + up, std::min(span / (bays / 2) - .1, x * 1.9), h, w);
				continue;
			}
			all = all + Row(bays, span, from + step * k + up, x, h, w);
			if (front && v.balcony != Balcony::None) for (size_t i = all.size() - bays; i < all.size(); i++) { all[i].dress = false; all[i].sill = false; }
		}
		return all;
	};
	b.Body({v.low.x, v.low.y, from}, v.high, v.wall, rows(across, width, true), rows(along, depth, false), rows(across, width, false), rows(along, depth, false));
	if (v.balcony != Balcony::None) this->AddBalconies(v, across, floors, from, step);

	if (on_ground) {
		Openings front;
		Opening low = like;
		low.surround = false;
		const double h = std::min(1.7, v.ground - 1.7);
		const Openings plain = Row(across, width, .95, std::min(1.25, width / across * .6), h, low);
		switch (v.street) {
			case Street::Shops: this->Shopfronts(v, front); break;
			case Street::Lobby: case Street::Homes: {
				front = this->Doors(width, v.street == Street::Lobby ? look::DARK : this->Any(look::DOORS), std::min(2.7, v.ground - .7));
				for (const Opening &w : plain) if (std::abs(w.Middle() - width / 2) > 1.1 + w.width / 2) front.push_back(w);
				if (v.street == Street::Lobby && !b.Far()) {
					const double c = (v.low.x + v.high.x) / 2;
					b.Block({c - 1.9, v.low.y - 1.5, v.ground - .62}, {c + 1.9, v.low.y, v.ground - .42}, {Paint, look::WHITE}, "b");
					for (double x : {-1.75, 1.75}) b.Beam({c + x, v.low.y - 1.4, -.5}, {c + x, v.low.y - 1.4, v.ground - .6}, .1, .1, {Paint, look::DARK});
				}
				break;
			}
			case Street::Arcade: {
				Opening arch = low;
				arch.arch = .5;
				arch.sill = false;
				arch.deep = .5;
				arch.dark = true;
				arch.columns = 1;
				arch.rows = 1;
				front = Row(std::max(2, static_cast<int>(width / 3)), width, .3, 2.0, v.ground - .9, arch);
				break;
			}
		}
		b.Body({v.low.x, v.low.y, 0}, {v.high.x, v.high.y, v.ground}, v.foot, front, Row(along, depth, .95, std::min(1.2, depth / along * .55), h, low), plain, Row(along, depth, .95, std::min(1.2, depth / along * .55), h, low));
		b.Foot(this->place, v.low.x, v.high.x, v.low.y, v.high.y);
		const bool wide = v.street != Street::Homes; // Shops and offices have no lawn at the street.
		const double middle = (v.low.x + v.high.x) / 2, edge = -this->hy - this->place.front + .02;
		b.Path(this->place, wide ? v.low.x : middle - 1.1, wide ? v.high.x : middle + 1.1, edge, v.low.y);
		if (v.street != Street::Shops) b.Steps(this->place, (v.low.x + v.high.x) / 2, v.low.y, 2.4, .5);
		for (double s : {-1.6, 1.6}) if (v.street != Street::Shops ) b.Lamp({(v.low.x + v.high.x) / 2 + s, v.low.y, 2.1}, -AWAY);
		if (v.street != Street::Shops && b.Near()) for (double s : {-1.0, 1.0}) if (this->Chance(.6)) b.Bush({(v.low.x + v.high.x) / 2 + s * (width / 2 - .9), v.low.y - .6, this->place.Ground(0, v.low.y - .6)}, .7);
		if (!b.Far()) b.Block({v.low.x - .2, v.low.y - .2, v.ground - .1}, {v.high.x + .2, v.high.y + .2, v.ground + .14}, {Plaster, v.band});
	}
	if (b.Near() && v.glazing != Glazing::Curtain) {
		for (int k = 1; k < floors; k++) if (v.quoins || v.glazing == Glazing::Bands) b.Block({v.low.x - .05, v.low.y - .05, from + step * k - .06}, {v.high.x + .05, v.low.y, from + step * k + .07}, {Plaster, v.band}, "b");
		if (v.quoins) for (double x : {v.low.x, v.high.x}) {
			const int stones = static_cast<int>((v.high.z - from - .3) / .62);
			for (int k = 0; k < stones; k++) {
				const double w = k % 2 == 0 ? .62 : .40, z = from + .2 + k * .62;
				b.Block({x < 0 ? x - .035 : x - w, v.low.y - .035, z}, {x < 0 ? x + w : x + .035, v.low.y + w * .7, z + .57}, {Plaster, v.band}, "bdt");
			}
		}
	}
	const double e = .36 * look::TRIM;
	const bool cornice = v.cornice && v.crown != Crown::Hip && !b.Far();
	if (cornice) {
		b.Block({v.low.x - e * .8, v.low.y - e, v.high.z - .1}, {v.high.x + e * .8, v.high.y + e * .8, v.high.z + .2}, {Plaster, v.band});
		if (b.Near()) for (double x = v.low.x + .1; x < v.high.x - .1; x += .8) b.Block({x, v.low.y - e * .75, v.high.z - .34}, {x + .2, v.low.y, v.high.z - .1}, {Plaster, v.band}, "bt");
	}

	const P3 top = v.high + UP * (cornice ? .2 : 0);
	switch (v.crown) {
		case Crown::None: break;
		case Crown::Parapet: this->FlatRoof(v.low, top, v.band); break;
		case Crown::Garden: this->FlatRoof(v.low, top, v.band, false); this->RoofGarden(v.low, top, top.z); break;
		case Crown::Hip: {
			const double t = b.Hip(v.low.x, v.high.x, v.low.y, v.high.y, v.high.z, 34, v.roof);
			b.Chimney(v.low.x + width * .25, (v.low.y + v.high.y) / 2 + .8, v.high.z + 1, t + 1, v.wall.material == Plaster ? BrickRed : v.wall.material, .8, 1.6, 4);
			break;
		}
		case Crown::Stepped: { // Gable with steps at the street.
			b.AddGable({v.low.x, v.high.x, v.low.y + .42, v.high.y, v.high.z, 40, v.wall, v.roof, v.band, false, false, true, .1});
			const double rise = width / 2 * std::tan(40 * PI / 180) + .9;
			constexpr int STAIRS = 5;
			for (int i = 0; i < STAIRS; i++) {
				const double half = width / 2 * (1 - static_cast<double>(i) / STAIRS), z = v.high.z + rise * i / STAIRS, c = (v.low.x + v.high.x) / 2;
				b.Block({c - half, v.low.y, z}, {c + half, v.low.y + .45, z + rise / STAIRS}, v.wall, "d");
				if (!b.Far()) b.Block({c - half - .06, v.low.y - .06, z + rise / STAIRS - .02}, {c + half + .06, v.low.y + .51, z + rise / STAIRS + .12}, {Plaster, v.band}, "d");
			}
			if (!b.Far()) b.Attic({v.low.x, v.low.y, 0}, RIGHT, width / 2, v.high.z + rise * .35, 1.1, 1.1, v.frame, true);
			break;
		}
		case Crown::Mansard: {
			const double s = 1.1, h = 2.2;
			const P3 c[] = {{v.low.x, v.low.y, top.z}, {v.high.x, v.low.y, top.z}, {v.high.x, v.high.y, top.z}, {v.low.x, v.high.y, top.z}};
			const P3 d[] = {c[0] + P3{s, s, h}, c[1] + P3{-s, s, h}, c[2] + P3{-s, -s, h}, c[3] + P3{s, -s, h}};
			for (int i = 0; i < 4; i++) {
				b.Polygon({c[i], c[(i + 1) % 4], d[(i + 1) % 4], d[i]}, v.roof);
				b.Ridge(c[i], d[i], v.roof, .08);
			}
			b.Block(d[0] + P3{-.1, -.1, -.05}, d[2] + P3{.1, .1, .16}, {Concrete, look::LEAD}, "d");
			for (int i = 0; i < across; i++) b.Dormer({v.low.x + width * (i + .5) / across, v.low.y + .12, top.z + .05}, RIGHT, 1.3, 1.6, 1.4);
			for (int i = 0; i < along; i++) {
				b.Dormer({v.high.x - .12, v.low.y + depth * (i + .5) / along, top.z + .05}, AWAY, 1.3, 1.6, 1.4);
				b.Dormer({v.low.x + .12, v.low.y + depth * (i + .5) / along, top.z + .05}, -AWAY, 1.3, 1.6, 1.4);
			}
			for (double x : {-.3, .3}) b.Chimney((v.low.x + v.high.x) / 2 + x * width, (v.low.y + v.high.y) / 2 + 1, d[0].z, d[0].z + 1.7, v.wall.material == Plaster ? BrickRed : v.wall.material, .8, 2, 4);
			break;
		}
	}
}

void Works::Drum(P3 at, double r, double low, double high, Finish wall, Tint frame, double storey, bool curtain)
{
	/* A round tower is a ring of flat walls. */
	const int sides = b.Far() ? 8 : 12;
	const int floors = std::max(1, static_cast<int>(std::lround((high - low) / storey)));
	const double step = (high - low) / floors;
	for (int i = 0; i < sides; i++) {
		auto corner = [&](int k) { const double a = 2 * PI * k / sides - PI / 2 - PI / sides; return at + P3{r * std::cos(a), r * std::sin(a), 0}; };
		const P3 p = corner(i), q = corner(i + 1), u = Unit(q - p);
		const double w = Length(q - p);
		Openings all;
		Opening o;
		o.frame = frame;
		o.head = o.dress = false;
		o.sill = !curtain;
		o.rows = curtain ? 1 : 2;
		for (int k = 0; k < floors; k++) all = all + Row(1, w, low + step * k + (curtain ? .25 : step * .25), curtain ? w - .1 : w * .6, curtain ? step - .35 : step * .55, o);
		b.Wall({p.x, p.y, 0}, u, w, low, high, wall, all);
	}
}

void Works::Statue(P3 at, double height, bool rider)
{
	const Finish stone{Stone, {}}, bronze{Paint, COPPER};
	b.Block(at + P3{-1.6, -1.6, -1.2}, at + P3{1.6, 1.6, .3}, stone, "d");
	b.Block(at + P3{-1.2, -1.2, .3}, at + P3{1.2, 1.2, .55}, stone, "d");
	const double base = height * .45;
	b.Block(at + P3{-.8, -.8, .55}, at + P3{.8, .8, base}, {Plaster, look::STONE}, "d");
	b.Block(at + P3{-.95, -.95, base}, at + P3{.95, .95, base + .18}, {Plaster, look::STONE});
	if (b.Near()) this->AddSign(at + P3{0, -.8, base * .55}, RIGHT, 1.1, .5, GOLD);
	const double s = (height - base) / 2.4;
	const P3 f = at + UP * (base + .18);
	if (rider) { // On a small engine, of course.
		b.Cylinder(f + P3{-.75 * s, 0, .55 * s}, f + P3{.45 * s, 0, .55 * s}, .3 * s, .3 * s, 8, bronze);
		b.Block(f + P3{.35 * s, -.33 * s, .15 * s}, f + P3{.85 * s, .33 * s, 1.15 * s}, bronze);
		b.Cylinder(f + P3{-.55 * s, 0, .8 * s}, f + P3{-.55 * s, 0, 1.25 * s}, .09 * s, .13 * s, 8, bronze);
		for (double x : {-.5, 0.0, .5}) b.Cylinder(f + P3{x * s, -.36 * s, .2 * s}, f + P3{x * s, .36 * s, .2 * s}, .2 * s, .2 * s, 8, bronze);
		return;
	}
	for (double x : {-.16, .16}) b.Cylinder(f + P3{x * s, 0, 0}, f + P3{x * s, 0, .9 * s}, .12 * s, .13 * s, 6, bronze);
	b.Turned(f, {{.24 * s, .85 * s}, {.33 * s, 1.5 * s}, {.12 * s, 1.72 * s}}, 8, bronze, .7);
	b.Ball(f + UP * (1.92 * s), P3{.19, .19, .22} * s, 8, bronze);
	b.Cylinder(f + UP * (2.05 * s), f + UP * (2.36 * s), .17 * s, .16 * s, 8, bronze); // Tall hat.
	b.Beam(f + P3{.3 * s, 0, 1.45 * s}, f + P3{.75 * s, -.25 * s, 1.8 * s}, .13 * s, .13 * s, bronze);
	b.Beam(f + P3{-.3 * s, 0, 1.45 * s}, f + P3{-.38 * s, -.1 * s, .85 * s}, .13 * s, .13 * s, bronze);
}

void Works::Lawn(double margin)
{
	/* Follows the ground in squares, a little above it. */
	const int n = b.Far() ? 1 : 4;
	for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) {
		auto at = [&](int x, int y) { const double u = -hx + margin + 2 * (hx - margin) * x / n, w = -hy + margin + 2 * (hy - margin) * y / n; return P3{u, w, this->place.Ground(u, w) + .06}; };
		b.Polygon({at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)}, {Material::Lawn, TURF});
	}
}

void Works::Fountain()
{
	const int sides = b.Near() ? 16 : 8;
	const Finish stone{Plaster, look::STONE}, water{Paint, WATER};
	const double r = std::min(hx, hy) - 1.2;
	b.Turned({}, {{r + .9, -1.2}, {r + .9, .10}, {0, .10}}, sides, {Paving, {}});
	b.Turned({}, {{r, .1}, {r, .75}, {r - .4, .75}, {r - .4, .3}}, sides, stone);
	b.Turned({}, {{r - .4, .55}, {0, .55}}, sides, water);
	b.Turned({}, {{.7, .5}, {.4, 1.5}, {.3, 1.5}, {1.5, 1.9}, {1.6, 2.05}, {0, 2.0}}, sides, stone);
	b.Turned({}, {{.25, 2.0}, {.15, 2.6}, {.7, 2.8}, {0, 2.85}}, sides / 2, stone);
	if (!b.Near()) return;
	for (int i = 0; i < 10; i++) { // Bows of water.
		const double a = 2 * PI * i / 10;
		const P3 d{std::cos(a), std::sin(a), 0};
		P3 last = d * 1.5 + UP * 2.05;
		for (int k = 1; k <= 4; k++) {
			const double t = k / 4.0;
			const P3 next = d * (1.5 + 1.2 * t) + UP * (2.05 + .5 * t - 2.0 * t * t);
			b.Beam(last, next, .09, .05, {Paint, {.86, .95, .99}});
			last = next;
		}
	}
	for (int i = 0; i < 4; i++) this->Bench({(i % 2 == 0 ? -1 : 1) * 2.2, (i < 2 ? -1 : 1) * (r + .3), .1}, i >= 2);
}

void Works::Park(bool formal)
{
	this->Lawn(.2);
	auto ground = [&](double x, double y) { return P3{x, y, this->place.Ground(x, y)}; };
	auto path = [&](Vec2 p, Vec2 q, double w) { b.Beam(ground(p.x, p.z) + UP * -.06, ground(q.x, q.z) + UP * -.06, w, .28, {Paving, {}}); };
	path({0, -hy - this->place.front + .05}, {0, hy - .3}, 1.5);
	path({-hx + .3, 0}, {hx - .3, 0}, 1.3);
	const int kind = formal ? 2 : static_cast<int>(this->plan.Pick(3)) + 1;
	const Tint colour = this->Chance(.5) ? look::DARK : look::WHITE;
	AddBoundary(b, this->place, kind, {-hx + .2, -hy + .2}, {-1.1, -hy + .2}, colour);
	AddBoundary(b, this->place, kind, {1.1, -hy + .2}, {hx - .2, -hy + .2}, colour);
	AddBoundary(b, this->place, kind, {-hx + .2, hy - .3}, {-hx + .2, -hy + .2}, colour, false, false);
	AddBoundary(b, this->place, kind, {hx - .2, -hy + .2}, {hx - .2, hy - .3}, colour, false, false);
	AddBoundary(b, this->place, kind, {hx - .2, hy - .3}, {-hx + .2, hy - .3}, colour);
	const size_t middle = this->plan.Pick(3);
	if (formal || middle == 0) { // Bed with flowers.
		b.Turned(ground(0, 0) - UP * .2, {{1.5, 0}, {1.5, .55}, {1.3, .55}, {0, .45}}, 10, {Stone, {}});
		b.Bush(ground(0, 0) + UP * .3, 1.2);
	} else if (middle == 1) { // Bandstand.
		const P3 c = ground(0, 0);
		b.Turned(c - UP * .6, {{2.1, 0}, {2.1, 1.0}, {0, 1.0}}, 8, {Stone, {}});
		if (!b.Far()) for (int i = 0; i < 8; i++) { const double a = 2 * PI * (i + .5) / 8; b.Beam(c + P3{1.85 * std::cos(a), 1.85 * std::sin(a), .4}, c + P3{1.85 * std::cos(a), 1.85 * std::sin(a), 2.9}, .1, .1, {Paint, look::WHITE}); }
		b.Spire(c.x, c.y, 2.4, c.z + 2.9, c.z + 4.4, {Slate, {}}, 8);
	} else { // Pond.
		b.Turned(ground(0, 0) - UP * .1, {{2.0, 0}, {2.0, .28}, {1.75, .28}, {1.75, .2}, {0, .2}}, b.Near() ? 14 : 8, {Paint, WATER});
	}
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) {
		const P3 p = ground(x * (hx - 2.3), y * (hy - 2.3));
		if (!formal || this->Chance(.4)) b.Tree(p, this->plan.Between(.55, .75), this->Chance(.3)); else b.Bush(p, 1.3);
		if (formal) b.Bush(ground(x * 2.3, y * (hy - 1.5)), .9);
	}
	for (double s : {-1.0, 1.0}) this->Bench(ground(s * 2.9, 1.2), true);
	for (double s : {-1.0, 1.0}) {
		const P3 p = ground(s * 1.1, -hy + .6);
		b.Mark(Anchor::Kind::Lamp, p + UP * 3.6);
		if (!b.Near()) continue;
		b.Cylinder(p - UP * .3, p + UP * 3.4, .07, .05, 6, {Paint, look::DARK});
		b.Cylinder(p + UP * 3.4, p + UP * 3.8, .13, .18, 6, {Glow, {1, .96, .82}});
		b.Cylinder(p + UP * 3.8, p + UP * 4.05, .24, .03, 6, {Paint, look::DARK});
	}
}

void Works::Church(Finish wall, Finish roof, Tint spire, bool round_top)
{
	const double w = hx - 1.0, y0 = -hy + 4.2, y1 = hy - .5, h = 5.6, t = 2.1, ty = -hy + .7;
	Opening tall;
	tall.arch = .6;
	tall.rows = 4;
	tall.frame = look::STONE;
	tall.trim = look::STONE;
	tall.dress = false;
	const Openings sides = Row(4, y1 - y0, 1.3, 1.0, 3.2, tall);
	b.Body({-w, y0, 0}, {w, y1, h}, wall, {}, sides, Row(1, 2 * w, 1.6, 2.0, 3.6, tall), sides);
	const double top = b.AddGable({-w, w, y0, y1, h, 50, wall, roof, look::WHITE, false});
	b.Attic({w, y1, 0}, -RIGHT, w, h + 1.6, 1.4, 1.4, look::STONE, true);
	b.Foot(this->place, -w, w, y0, y1);
	if (!b.Far()) for (int i = 0; i < 5; i++) for (double s : {-1.0, 1.0}) { // Buttresses.
		const double y = y0 + .2 + (y1 - y0 - .4) * i / 4;
		b.Block({s > 0 ? w : -w - .55, y - .22, -1}, {s > 0 ? w + .55 : -w, y + .22, 3.6}, wall, "d");
		b.Block({s > 0 ? w : -w - .3, y - .22, 3.6}, {s > 0 ? w + .3 : -w, y + .22, 4.6}, wall, "d");
	}
	const double tz = top + 1.6;
	Openings front = this->Doors(2 * t, this->Any(look::DOORS), 2.9);
	front[0].arch = 0;
	front = front + Row(1, 2 * t, 4.4, 1.2, 2.4, tall);
	const Openings bells = Row(1, 2 * t, tz - 2.9, 1.5, 2.1, tall);
	b.Body({-t, ty, 0}, {t, ty + 2 * t, tz}, wall, front + bells, bells, bells, bells);
	b.Foot(this->place, -t, t, ty, ty + 2 * t);
	b.Steps(this->place, 0, ty, 2.6, .5);
	b.Path(this->place, -1.2, 1.2, -this->hy - this->place.front + .02, ty - .4);
	if (!b.Far()) {
		b.Block({-t - .15, ty - .15, tz - 3.4}, {t + .15, ty + 2 * t + .15, tz - 3.2}, {Plaster, look::STONE});
		b.Block({-t - .25, ty - .25, tz - .1}, {t + .25, ty + 2 * t + .25, tz + .2}, {Plaster, look::STONE});
		const P3 c{0, ty - .06, tz - 4.4}; // Clock.
		b.Cylinder(c + AWAY * .1, c - AWAY * .06, .75, .75, b.Near() ? 16 : 8, {Paint, look::WHITE});
		b.Beam(c - AWAY * .1, c + P3{.05, -.1, .55}, .06, .04, {Paint, look::DARK});
		b.Beam(c - AWAY * .1, c + P3{.36, -.1, -.1}, .07, .04, {Paint, look::DARK});
	}
	if (round_top) {
		b.Turned({0, ty + t, tz + .2}, {{t, 0}, {t * .95, .8}, {t * .6, 1.8}, {0, 2.3}}, 8, {Plaster, spire});
	} else {
		b.Spire(0, ty + t, t + .15, tz + .2, tz + 6.5, {spire.r > .99 ? Slate : Paint, spire});
	}
	if (!b.Near()) return;
	for (int i = 0; i < 6; i++) { // Old graves.
		const double x = (i % 2 == 0 ? -1 : 1) * this->plan.Between(3, hx - .8), y = this->plan.Between(-hy + .6, -hy + 3.2), z = this->place.Ground(x, y);
		b.Block({x - .28, y - .07, z - .3}, {x + .28, y + .07, z + this->plan.Between(.6, 1)}, {Stone, {}}, "d");
	}
	b.Bush({-hx + 1, -hy + 1.6, this->place.Ground(-hx + 1, -hy + 1.6)}, 1);
	b.Climber(this->place, {-w, y0, 0}, RIGHT, w - t, h, {});
}

void Works::TownRow()
{
	const double y0 = -hy + .9, y1 = hy - .8, h = 6.7, w = (2 * hx - .2) / 3;
	const Finish roof{this->Chance(.6) ? Slate : Clay, {}};
	const size_t first = this->plan.Pick(4);
	b.shutters = this->Chance(.25) ? std::optional(this->Any(look::PAINTS)) : std::nullopt;
	b.flowers = this->plan.Between(0, .5);
	const bool dormers = this->Chance(.7), bays = this->Chance(.4);
	for (int i = 0; i < 3; i++) {
		const double a = -hx + .1 + i * w, e = a + w;
		const Finish wall = std::array{Finish{BrickRed, {}}, this->Stucco(), Finish{BrickBuff, {}}, this->Stucco()}[(first + i) % 4];
		const bool flip = this->Chance(.5);
		Opening o;
		o.surround = wall.material != Plaster;
		if (this->Chance(.3)) o.rows = 3;
		if (this->Chance(.2)) o.arch = .28, o.surround = false;
		Opening door = o;
		door.door = true;
		door.arch = 0;
		door.x = flip ? w - 1.6 : .55;
		door.z = .3;
		door.width = 1.05;
		door.height = 2.55;
		door.leaf = this->Chance(.5) ? this->Any(look::DOORS) : look::PAINTS[this->plan.Pick(5)];
		Openings front = Row(2, w, 4.0, 1.15, 1.7, o);
		front.push_back(door);
		const double c = a + (flip ? 1.55 : w - 1.6);
		Opening big = o;
		big.arch = 0;
		big.columns = 3;
		if (bays && !b.Far()) { // Bay at the street.
			b.Body({c - 1.15, y0 - .6, 0}, {c + 1.15, y0, 3.1}, wall, Row(1, 2.3, 1, 1.6, 1.7, big));
			b.Foot(this->place, c - 1.15, c + 1.15, y0 - .6, y0);
			const P3 q[] = {{c - 1.3, y0 - .75, 3.1}, {c + 1.3, y0 - .75, 3.1}, {c + 1.3, y0, 3.55}, {c - 1.3, y0, 3.55}};
			b.Slab(q, .1, roof.material, look::WHITE);
		} else {
			big.x = c - 1 - a;
			big.z = 1;
			big.width = 2;
			big.height = 1.75;
			front.push_back(big);
		}
		b.Wall({a, y0, 0}, RIGHT, w, 0, h, wall, front);
		b.Wall({e, y1, 0}, -RIGHT, w, 0, h, wall, Row(2, w, 1, 1.2, 1.3) + Row(2, w, 3.9, 1.2, 1.4));
		if (i == 0) b.Wall({a, y1, 0}, -AWAY, y1 - y0, 0, h, wall, this->place.left ? Openings{} : Row(1, y1 - y0, 4, .9, 1.4));
		if (i == 2) b.Wall({e, y0, 0}, AWAY, y1 - y0, 0, h, wall, this->place.right ? Openings{} : Row(1, y1 - y0, 4, .9, 1.4));
		Builder::Gable g{a, e, y0, y1, h, 40, wall, roof};
		g.start = i == 0;
		g.end = i == 2;
		const double top = b.AddGable(g);
		b.Chimney(i < 2 ? e - .05 : e - .45, .3, h + 1.5, top + this->plan.Between(1, 1.6), BrickRed, .7, 1.5, 4);
		if (b.Near()) {
			b.Block({a, y0 - .1, h - .42}, {e, y0, h - .22}, {Plaster, look::WHITE});
			b.Block({a, y0 - .05, 3.6}, {e, y0, 3.74}, {Plaster, look::WHITE});
		}
		const double d = a + door.Middle();
		if (!b.Far()) b.Block({d - .85, y0 - .62, 3.02}, {d + .85, y0, 3.16}, {Paint, look::WHITE});
		if (dormers) b.Dormer({a + w / 2, y0 + 1.3, h + 1.2}, RIGHT, 1.25, 1.35, 1.7);
		b.Steps(this->place, d, y0, 1.4, .55);
		b.Path(this->place, d - .6, d + .6, -this->hy - this->place.front + .02, y0 - .5);
		b.Lamp({d + (flip ? -.8 : .8), y0, 1.9}, -AWAY);
	}
	b.Foot(this->place, -hx + .1, hx - .1, y0, y1);
	const double edge = h - look::EAVES * std::tan(40 * PI / 180) + look::ROOF * .8;
	b.Gutter({-hx, y0 - look::EAVES, edge}, {hx, y0 - look::EAVES, edge}, -AWAY, .335);
	if (this->Chance(.4)) b.Climber(this->place, {-hx + .1, y0, 0}, RIGHT, .55, h, {});
}

void Works::Stadium(bool modern)
{
	const double h = GetHouseSpec(modern ? 29 : 20).height, deep = 5, fx = hx - deep - .6, fy = hy - deep - .6;
	const Tint seats = look::PAINTS[this->plan.Pick(5)];
	/* Field with stripes. */
	const int stripes = b.Far() ? 2 : 8;
	for (int i = 0; i < stripes; i++) b.Block({-fx + 2 * fx * i / stripes, -fy, -.6}, {-fx + 2 * fx * (i + 1) / stripes, fy, .08}, {Material::Lawn, TURF * (i % 2 == 0 ? 1 : .86)}, "dfblr");
	if (!b.Far()) {
		auto line = [&](double x0, double y0, double x1, double y1) { b.Block({x0, y0, .08}, {x1, y1, .10}, {Paint, look::WHITE}, "dfblr"); };
		line(-.06, -fy + .5, .06, fy - .5);
		for (double s : {-1.0, 1.0}) {
			line(-fx + .5, s * (fy - .5) - .06, fx - .5, s * (fy - .5) + .06);
			line(s * (fx - .5) - .06, -fy + .5, s * (fx - .5) + .06, fy - .5);
			b.Beam({s * (fx - .5), -1.4, 0}, {s * (fx - .5), -1.4, 1.6}, .1, .1, {Paint, look::WHITE});
			b.Beam({s * (fx - .5), 1.4, 0}, {s * (fx - .5), 1.4, 1.6}, .1, .1, {Paint, look::WHITE});
			b.Beam({s * (fx - .5), -1.4, 1.6}, {s * (fx - .5), 1.4, 1.6}, .1, .1, {Paint, look::WHITE});
		}
	}
	/* Stands on four sides. The wall outside goes down to the ground. */
	b.Foot(this->place, -hx + .1, hx - .1, -hy + .1, -hy + 1);
	b.Foot(this->place, -hx + .1, hx - .1, hy - 1, hy - .1);
	const Finish wall = modern ? Finish{Plaster, look::WHITE} : Finish{BrickRed, {}};
	const int rows = b.Near() ? 7 : b.Far() ? 1 : 3;
	const double high = h * (modern ? .52 : .45);
	for (int side = 0; side < 4; side++) {
		const bool x_side = side % 2 == 0; // Along x.
		const double s = side < 2 ? 1 : -1, reach = x_side ? hy : hx, half = x_side ? hx - .1 : hy - deep - .1;
		const P3 u = x_side ? RIGHT * s : AWAY * s, n = Cross(u, UP), o = n * (reach - .1);
		Opening arch;
		arch.arch = modern ? 0 : .5;
		arch.dress = false;
		arch.dark = true;
		arch.sill = false;
		const int bays = static_cast<int>(half * 2 / 3.6);
		Openings holes = Row(bays, half * 2, .5, modern ? 2.8 : 1.7, high * .55, arch);
		if (side == 0 && bays > 2) { holes[bays / 2].door = true; holes[bays / 2].z = .16; holes[bays / 2].leaf = seats; }
		b.Wall(o - u * half, u, half * 2, -1, high, wall, holes);
		for (int i = 0; i < rows; i++) {
			const double in = deep - deep * i / rows, z = .7 + (high - .9) * (i + 1) / rows;
			b.Box({-half, in - deep / rows - .02, -.5}, {half, in, z}, {Concrete, look::WHITE}, "d", o, -u);
			b.Box({-half, in - deep / rows, z - .02}, {half, in - deep / rows * .5, z + .28}, {Paint, i % 3 == 2 ? look::WHITE : seats}, "d", o, -u);
		}
		b.Box({-half, -.35, high - .4}, {half, .05, high + .9}, wall, "d", o, u);
		if (!x_side && !modern) continue;
		/* Roof over the stand. */
		const double low = h * .78;
		const P3 q[] = {o + u * half + UP * low + n * .4, o - u * half + UP * low + n * .4, o - u * half + UP * (low + .9) - n * (deep + .3), o + u * half + UP * (low + .9) - n * (deep + .3)};
		const P3 r[] = {q[1], q[0], q[3], q[2]};
		b.Slab(r, .25, modern ? Paint : Slate, look::WHITE, modern ? seats : PLAIN);
		if (b.Far()) continue;
		for (int i = 0; i <= 4; i++) { const double x = -half + .5 + (half * 2 - 1) * i / 4; b.Beam(o + u * x + UP * (high - .5) - n * .2, o + u * x + UP * low - n * .2, .18, .18, {Paint, look::WHITE}); }
	}
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) { // Lights on masts.
		const P3 p{x * (hx - .8), y * (hy - .8), 0};
		b.Mark(Anchor::Kind::Lamp, p + UP * (h + 3));
		b.Cylinder(p, p + UP * (h + 3), .2, .12, 6, {Paint, STEEL});
		b.Beam(p + UP * (h + 3) + P3{-.9, 0, 0}, p + UP * (h + 3) + P3{.9, 0, 0}, .2, 1.1, {Glow, {1, .97, .85}});
		if (b.Near() && x * y > 0) this->Flag({p.x * .9, p.y, high + .5}, 3);
	}
}

void Works::Theatre()
{
	const double h = GetHouseSpec(28).height - 1.5, y0 = -hy + 2.2;
	Volume v;
	v.low = {-hx + .3, y0, 0};
	v.high = {hx - .3, hy - .5, h};
	v.wall = {Plaster, look::PLASTERS[this->plan.Pick(2)]};
	v.foot = {Stone, {}};
	v.glazing = Glazing::Round;
	v.storey = 4.3;
	v.crown = Crown::None;
	v.band = look::STONE;
	this->Add(v);
	b.AddGable({v.low.x, v.high.x, y0, v.high.y, h + .2, 24, v.wall, {Slate, {}}, look::STONE, false});
	b.Attic({v.low.x, y0, 0}, RIGHT, hx - .3, h + 1.4, 1.3, 1.3, GOLD, true);
	/* Columns with a triangle above. */
	const double w = hx - 1.2, z = h * .66;
	b.Block({-w, -hy + .3, -1}, {w, y0, .3}, {Paving, {}}, "db");
	const int count = 6, sides = b.Near() ? 12 : b.Far() ? 4 : 6;
	for (int i = 0; i < count; i++) {
		const P3 p{-w + .5 + (2 * w - 1) * i / (count - 1), -hy + .8, .3};
		b.Turned(p, {{.42, 0}, {.42, .25}, {.3, .35}, {.25, z - .8}, {.42, z - .4}, {.42, z - .3}}, sides, {Plaster, look::WHITE});
	}
	b.Block({-w - .1, -hy + .3, z}, {w + .1, y0, z + .7}, {Plaster, look::WHITE}, "b");
	b.AddGable({-w - .1, w + .1, -hy + .3, y0, z + .7, 22, {Plaster, look::WHITE}, {Slate, {}}, look::STONE, false, true, false, .15});
	this->AddSign({0, -hy + .3, z + .12}, RIGHT, w * 1.3, .46, RED);
	this->Flag({0, y0 + .5, h + 3}, 3);
}

void Works::Cinema()
{
	const double h = GetHouseSpec(31).height;
	const Tint neon = this->Any(TOYS);
	Volume v;
	v.low = {-hx + .2, -hy + 1.4, 0};
	v.high = {hx - .2, hy - .4, h - 1};
	v.wall = this->Stucco();
	v.foot = {Plaster, look::DARK * 1.6};
	v.street = Street::Shops;
	v.glazing = Glazing::Modern;
	v.storey = 4;
	v.bay = 4;
	this->Add(v);
	/* Tall fin with a sign, and a canopy with lights. */
	b.Block({-.9, -hy + .5, 4.2}, {.9, -hy + 1.5, h + 2.5}, {Paint, neon});
	b.Block({-hx + .6, -hy - .2, 3.6}, {hx - .6, -hy + 1.4, 4.2}, {Paint, look::WHITE}, "b");
	if (b.Far()) return;
	for (int i = 0; i < 6; i++) b.Box({-.5, 0, 0}, {.5, .06, .8}, {Paint, look::WHITE}, "b", {0, -hy + .5, 5 + i * (h - 4.5) / 6}, RIGHT);
	b.Box({-hx + 1, 0, 0}, {hx - 1, .05, .34}, {Paint, neon}, "b", {0, -hy - .2, 3.73}, RIGHT);
	if (b.Near()) for (double x = -hx + .8; x < hx - .7; x += .45) b.Ball({x, -hy - .24, 3.62}, {.07, .07, .07}, 4, {Glow, {1, .92, .6}});
}

void Works::Storehouse()
{
	const double h = GetHouseSpec(18).height, x0 = -hx + .3, x1 = hx - .3, y0 = -hy + 1.2, y1 = hy - .4;
	Opening o;
	o.arch = .28;
	o.dress = false;
	Opening door;
	door.door = true;
	door.arch = 0;
	door.light = 0;
	door.leaf = this->Any(SHOPS);
	const Openings front = Row(3, x1 - x0, .16, 2.7, 3, door) + Row(5, x1 - x0, 4.4, 1.4, 1.6, o) + Row(5, x1 - x0, 7.4, 1.4, 1.6, o), side = Row(5, y1 - y0, 1.2, 1.4, 1.6, o) + Row(5, y1 - y0, 4.4, 1.4, 1.6, o) + Row(5, y1 - y0, 7.4, 1.4, 1.6, o);
	const Finish wall = this->Brick();
	b.Body({x0, y0, 0}, {x1, y1, h - 1.5}, wall, front, side, side, side);
	const double w = (x1 - x0) / 2;
	for (int i = 0; i < 2; i++) b.AddGable({x0 + w * i, x0 + w * (i + 1), y0, y1, h - 1.5, 35, wall, {Slate, {}}, look::STONE, false, true, true, .2});
	b.Foot(this->place, x0, x1, y0, y1);
	if (b.Far()) return;
	b.Block({x0, y0 - 1, -1}, {x1, y0, .14}, {Concrete, {}}, "db"); // Ramp with goods.
	b.Beam({0, y0 - 1.2, h - 1.6}, {0, y0 + .5, h - 1.6}, .2, .25, {Paint, look::DARK});
	if (!b.Near()) return;
	b.Beam({0, y0 - 1.1, h - 1.7}, {0, y0 - 1.1, h - 5}, .03, .03, {Paint, look::DARK});
	for (int i = 0; i < 6; i++) {
		const double x = x0 + 1 + b.dice.Next() * (x1 - x0 - 2), s = b.dice.Between(.25, .4);
		b.Block({x - s, y0 - .2 - 2 * s, .14}, {x + s, y0 - .2, .14 + 2 * s}, {Boards, this->b.Any(look::TIMBERS)}, "d");
	}
}

void Works::ShoppingCentre()
{
	const double h = GetHouseSpec(32).height;
	Volume v;
	v.wall = this->Stucco();
	v.street = Street::Shops;
	v.glazing = Glazing::Modern;
	v.storey = 3.8;
	v.bay = 3.4;
	v.balcony = Balcony::None;
	v.low = {-hx + .3, -hy + 1.4, 0};
	v.high = {-3.5, hy - .4, h - 4};
	this->Add(v);
	v.low.x = 3.5;
	v.high.x = hx - .3;
	v.wall = this->Stucco();
	this->Add(v);
	/* Glass hall in the middle with a round roof. */
	Opening pane;
	pane.sill = pane.head = pane.dress = false;
	pane.frame = GLASS_FRAME;
	pane.rows = 1;
	Openings front = this->Doors(7, look::DARK, 3);
	for (int k = 1; k < 4; k++) front = front + Row(4, 7, .4 + k * (h - 4) / 4, 1.6, (h - 4) / 4 - .2, pane);
	b.Body({-3.5, -hy + .8, 0}, {3.5, hy - .4, h - 3.6}, {Paint, look::WHITE}, front);
	b.Foot(this->place, -3.5, 3.5, -hy + .8, hy - .4);
	const int sides = b.Near() ? 8 : 4;
	for (int i = 0; i < sides; i++) {
		auto at = [&](int k, double y) { const double a = PI * k / sides; return P3{3.6 * std::cos(a), y, h - 3.6 + 3.2 * std::sin(a)}; };
		const double y0 = -hy + .6, y1 = hy - .3;
		b.Polygon({at(i, y0), at(i, y1), at(i + 1, y1), at(i + 1, y0)}, {Paint, {.62, .82, .88}});
		b.Polygon({P3{0, y0, h - 3.6}, at(i, y0), at(i + 1, y0)}, {Paint, {.70, .87, .92}});
		b.Polygon({P3{0, y1, h - 3.6}, at(i + 1, y1), at(i, y1)}, {Paint, {.70, .87, .92}});
		if (b.Near()) b.Beam(at(i, y0), at(i, y1), .12, .12, {Paint, look::WHITE});
	}
	if (b.Near()) for (double y = -hy + .6; y < hy; y += 3.4) for (int i = 0; i < sides; i++) {
		auto at = [&](int k) { const double a = PI * k / sides; return P3{3.65 * std::cos(a), y, h - 3.6 + 3.25 * std::sin(a)}; };
		b.Beam(at(i), at(i + 1), .12, .12, {Paint, look::WHITE});
	}
	for (double x : {-2.0, 2.0}) b.Tree({x * 3.6, -hy + .4, this->place.Ground(x * 3.6, -hy + .4)}, .4);
}

/** Buildings of the toy world. */
bool Works::Toy(uint8_t type, double h)
{
	const Tint c = this->Any(TOYS), d = TOYS[(this->plan.Pick(5) + 1) % 6];
	const int round = b.Near() ? 16 : b.Far() ? 6 : 10;
	auto door = [&](P3 at, Tint t) {
		b.Box({-.65, 0, 0}, {.65, .12, 2.1}, {Paint, look::WHITE}, "b", at, RIGHT);
		b.Box({-.5, .12, 0}, {.5, .16, 1.95}, {Paint, t}, "b", at, RIGHT);
		if (b.Near()) b.Ball(at + P3{.36, -.2, 1}, {.07, .07, .07}, 6, {Paint, GOLD});
	};
	auto window = [&](P3 at, double size) { b.Attic(at, RIGHT, 0, 0, size, size, look::WHITE, true); };
	auto base = [&](double r) { b.Turned({}, {{r, -1.5}, {r, .1}, {0, .1}}, round, {Paving, {}}); };
	switch (type) {
		case 61: this->Church({Plaster, look::WHITE}, {Slate, {}}, c, true); return true;
		case 63: { // Mushrooms.
			for (int i = 0; i < (b.Far() ? 1 : 3); i++) {
				const double s = i == 0 ? 1 : .34;
				const P3 at = i == 0 ? P3{} : P3{i == 1 ? -3.3 : 3.2, -2.2 + i * .4, this->place.Ground(0, -2.2)};
				b.Turned(at, {{1.9 * s, -1.2}, {1.7 * s, .5 * h * s}, {1.6 * s, .62 * h * s}}, round, {Plaster, look::PLASTERS[0]});
				b.Turned(at, {{1.6 * s, .62 * h * s}, {3.6 * s, .58 * h * s}, {3.7 * s, .7 * h * s}, {2.9 * s, 1.0 * h * s}, {1.5 * s, 1.24 * h * s}, {0, 1.3 * h * s}}, round, {Paint, c});
				for (int k = 0; b.Near() && k < 9; k++) {
					const double a = k * 2.4, r = k % 3 == 0 ? 3.35 : k % 3 == 1 ? 2.3 : 1.1, z = k % 3 == 0 ? .84 : k % 3 == 1 ? 1.13 : 1.285;
					b.Ball(at + P3{r * std::cos(a), r * std::sin(a), z * h} * s, P3{.4, .4, .2} * s, 6, {Paint, look::WHITE});
				}
			}
			door({0, -1.78, .1}, d);
			window({1.15, -1.45, 1.7}, .5);
			return true;
		}
		case 69: { // Shoe.
			const Finish leather{Plaster, c};
			b.Turned({-hx + 6.2, 0, 0}, {{5.6, -1}, {5.6, .5}, {5.2, .5}}, round, {Paint, look::DARK}, .8);
			b.Turned({hx - 5.6, 0, 0}, {{5.2, -1}, {5.2, .5}, {4.8, .5}}, round, {Paint, look::DARK}, .85);
			b.Block({-hx + 6, -4.45, -1}, {hx - 5.6, 4.45, .5}, {Paint, look::DARK}, "d");
			b.Ball({hx - 5.6, 0, .5}, {4.8, 4, 3.6}, round, leather);
			b.Turned({-hx + 5.5, 0, 0}, {{5, .5}, {4.7, 3}, {4.2, h - 1}, {4.5, h - .6}, {4.5, h}, {3.9, h}}, round, leather, .82);
			b.Spire(-hx + 5.5, 0, 4.6, h, h + 3.6, {Clay, {}}, 8);
			b.Chimney(-hx + 4.2, 1.2, h + 1, h + 4.2, BrickRed);
			const P3 back{-hx + 5.5, 0, 3.2}, tip{hx - 4.6, 0, 1.6}; // The upper side slopes down to the toe.
			b.Beam(back, tip, 6.4, 4, leather);
			for (int i = 0; i < 4 && !b.Far(); i++) {
				const P3 p = back + (tip - back) * (.47 + i * .12) + UP * 2.12;
				b.Beam(p + P3{-.25, -1.6, 0}, p + P3{.25, 1.6, 0}, .2, .2, {Paint, look::WHITE});
			}
			door({-hx + 5.5, -4.1, .5}, d);
			for (double x : {-2.4, 2.4}) window({-hx + 5.5 + x, -3.35, h * .62}, .9);
			window({hx - 5.6, -3.72, 2.2}, .9);
			return true;
		}
		case 68: case 62: { // Blocks on top of each other.
			base(std::min(hx, hy) - .2);
			const bool tower = type == 68;
			const int count = tower ? 6 : 2;
			const double size = h / count;
			for (int i = 0; i < count; i++) {
				const double w = std::min({hx - .5, hy - .5, tower ? size * .9 + .9 - i * .12 : 9.0}), shift = tower ? this->plan.Between(-.45, .45) : 0;
				const double dx = tower ? w : hx - .6 - i * .8, dy = tower ? w : hy - .6 - i * .5;
				b.Body({shift - dx, -dy, i * size + .1}, {shift + dx, dy, (i + 1) * size + .1}, {Paint, TOYS[(i * 5 + type) % 6]}, i == 0 ? Openings{} : Row(2, dx * 2, i * size + size * .3, 1.3, size * .42), Row(2, dy * 2, i * size + size * .3, 1.3, size * .42), {}, Row(2, dy * 2, i * size + size * .3, 1.3, size * .42));
				b.Block({shift - dx, -dy, (i + 1) * size}, {shift + dx, dy, (i + 1) * size + .1}, {Paint, TOYS[(i * 5 + type) % 6]}, "dfblr");
				if (i == 0) door({shift, -dy, .12}, d);
			}
			for (double x : {-1.2, 1.2}) b.Cylinder({x * 1.4, 0, h}, {x * 1.4, 0, h + .8}, 1.1, 1.1, round, {Paint, d});
			return true;
		}
		case 70: { // Drums.
			base(hx - .3);
			for (int i = 0; i < 3; i++) {
				const double r = hx - .7 - i * 1.3, z = h * i / 3, t = h / 3;
				const Tint w = TOYS[(i + type) % 6];
				this->Drum({}, r, z, z + t, {Paint, w}, look::WHITE, t / 2, false);
				b.Turned({0, 0, z + t}, {{r + .25, -.6}, {r + .25, .1}, {0, .15}}, 12, {Paint, GOLD});
				for (int k = 0; !b.Far() && k < 12; k++) {
					auto at = [&](double n, double up) { const double a = 2 * PI * n / 12; return P3{(r + .12) * std::cos(a), (r + .12) * std::sin(a), z + up}; };
					b.Beam(at(k, .4), at(k + .5, t - .6), .09, .09, {Paint, look::WHITE});
					b.Beam(at(k + .5, t - .6), at(k + 1, .4), .09, .09, {Paint, look::WHITE});
				}
			}
			for (double s : {-1.0, 1.0}) b.Cylinder({s * 2.2, 0, h + .2}, {-s * 1.4, 0, h + 3.4}, .16, .12, 6, {Boards, look::TIMBERS[2]});
			door({0, -hx + .72, .1}, d);
			return true;
		}
		case 71: { // Igloo.
			const Finish ice{Concrete, {.90, .97, 1}};
			b.Turned({0, .6, 0}, {{3.6, -1}, {3.6, .4}, {3.3, 1.7}, {2.4, 2.9}, {1.1, 3.5}, {0, 3.6}}, round, ice);
			b.Turned({0, -2.6, 0}, {{1.3, -1}, {1.3, .5}, {1.0, 1.5}, {0, 1.9}}, round, ice, 1.3);
			b.Box({-.55, 0, 0}, {.55, .06, 1.2}, {Paint, look::DARK}, "b", {0, -4.24, 0}, RIGHT);
			this->Flag({2.2, .6, 2.9}, 1.8);
			return true;
		}
		case 72: { // Tepees.
			for (int i = 0; i < 3; i++) {
				const P3 at{i == 0 ? -1.6 : i == 1 ? 2.4 : .8, i == 0 ? .6 : i == 1 ? -.4 : 2.9, 0};
				const double s = i == 0 ? 1 : .72, r = 2.5 * s, t = h * 1.1 * s;
				b.Turned(at, {{r, -.8}, {r * .72, t * .36}, {r * .56, t * .5}, {.12, t}}, b.Far() ? 6 : 10, {Plaster, look::PLASTERS[i]});
				b.Turned(at, {{r * .735, t * .35}, {r * .58, t * .49}}, b.Far() ? 6 : 10, {Paint, TOYS[(i + type) % 6]});
				for (int k = 0; b.Near() && k < 4; k++) { const double a = k * PI / 2; b.Beam(at + UP * (t * .92), at + P3{.5 * std::cos(a), .5 * std::sin(a), t + .7}, .07, .07, {Paint, look::TIMBERS[1]}); }
				b.Polygon({at + P3{-.5 * s, -r * .97, .15}, at + P3{.5 * s, -r * .97, .15}, at + P3{0, -r * .76, t * .34}}, {Paint, look::DARK});
			}
			return true;
		}
		case 73: { // Jack in the box.
			Volume v;
			v.low = {-hx + .5, -hy + 1, 0};
			v.high = {hx - .5, hy - .5, h - 5};
			v.wall = {Paint, c};
			v.foot = {Paint, d};
			v.street = Street::Shops;
			this->Add(v);
			b.Beam({v.low.x, v.high.y - .1, v.high.z + .4}, {v.low.x + 1, v.high.y + .1, v.high.z + 5.2}, .3, 1, {Paint, d});
			for (int i = 0; i < 5; i++) b.Turned({0, 0, v.high.z + .4 + i * .65}, {{1.2, 0}, {1.5, .3}, {1.2, .62}}, round, {Paint, i % 2 == 0 ? look::WHITE : d});
			const P3 head{0, 0, v.high.z + 5};
			b.Ball(head, {1.8, 1.8, 1.8}, round, {Paint, {.99, .84, .70}});
			b.Ball(head - AWAY * 1.8, {.4, .4, .4}, 8, {Paint, RED});
			for (double x : {-.65, .65}) b.Ball(head + P3{x, -1.55, .5}, {.22, .2, .3}, 6, {Paint, look::DARK});
			b.Cylinder(head + UP * 1.3, head + UP * 4, 1.5, .1, round, {Paint, c});
			b.Ball(head + UP * 4.1, {.35, .35, .35}, 8, {Paint, GOLD});
			return true;
		}
		case 74: { // Bottle.
			base(hx - .3);
			const double r = hx - 1.2;
			this->Drum({}, r, .1, h * .55, {Paint, {.45, .75, .60}}, look::WHITE, 3.4, false);
			b.Turned({0, 0, h * .55}, {{r, 0}, {r * .9, h * .08}, {r * .42, h * .2}, {r * .36, h * .36}, {r * .44, h * .37}, {r * .44, h * .4}}, round, {Paint, {.45, .75, .60}});
			b.Turned({0, 0, h * .95}, {{r * .4, 0}, {r * .4, h * .07}, {0, h * .07}}, round, {Paint, RED});
			b.Turned({0, 0, h * .25}, {{r + .06, 0}, {r + .06, h * .14}}, round, {Paint, look::WHITE});
			b.Awning({0, -r * .97, 0}, RIGHT, -2, 2, 2.5, 3.2, 1.2, c);
			door({0, -r * .97, .1}, d);
			return true;
		}
		case 75: { // Pencil.
			base(hx - .3);
			const double r = hx - 1.4;
			this->Drum({}, r, .1, h * .78, {Paint, TOYS[2]}, look::WHITE, 3.5, false);
			b.Turned({}, {{r + .1, h * .02}, {r + .1, h * .09}}, 12, {Paint, RED});
			b.Turned({0, 0, h * .78}, {{r, 0}, {r * .3, h * .16}}, 12, {Boards, {.98, .85, .65}});
			b.Turned({0, 0, h * .94}, {{r * .3, 0}, {0, h * .07}}, 12, {Paint, look::DARK});
			door({0, -r * .97, .1}, c);
			return true;
		}
		case 76: { // Soldier.
			b.Block({-hx + .4, -hy + .4, -1.2}, {hx - .4, hy - .4, .6}, {Paint, TOYS[3]}, "d");
			const double s = h / 14;
			for (double x : {-1.0, 1.0}) {
				b.Cylinder({x * s, 0, .6}, {x * s, 0, 5 * s}, .75 * s, .8 * s, round, {Paint, {.25, .32, .50}});
				b.Ball({x * s, -.4 * s, .75}, P3{.85, 1.2, .55} * s, 8, {Paint, look::DARK});
				b.Cylinder({x * 2.3 * s, 0, 8.6 * s}, {x * 2.5 * s, 0, 5.2 * s}, .6 * s, .5 * s, 8, {Paint, RED});
				b.Ball({x * .5 * s, -1.15 * s, 10.3 * s}, P3{.16, .12, .2} * s, 6, {Paint, look::DARK});
			}
			b.Turned({}, {{1.7 * s, 4.8 * s}, {1.9 * s, 6.5 * s}, {2.1 * s, 8.4 * s}, {.7 * s, 9.1 * s}}, round, {Paint, RED}, .75);
			b.Turned({}, {{1.86 * s, 5.8 * s}, {1.93 * s, 6.3 * s}}, round, {Paint, look::WHITE}, .77);
			b.Ball({0, 0, 10.2 * s}, P3{1.25, 1.25, 1.3} * s, round, {Paint, {.99, .84, .70}});
			b.Turned({}, {{1.35 * s, 10.9 * s}, {1.4 * s, 13.4 * s}, {.9 * s, 14 * s}, {0, 14.1 * s}}, round, {Paint, look::DARK});
			door({0, -1.42 * s, .62}, d);
			return true;
		}
		case 77: { // Teapot.
			const double r = 4;
			b.Turned({}, {{2.8, -1.2}, {2.9, .3}, {r, 2}, {r, 3.6}, {2.8, 5.4}, {2.4, 5.6}}, round, {Paint, c});
			b.Turned({0, 0, 5.6}, {{2.6, 0}, {2.2, .8}, {.4, 1.4}, {.3, 1.6}}, round, {Paint, look::WHITE});
			b.Ball({0, 0, 7.4}, {.5, .5, .5}, 8, {Paint, d});
			b.Turned({}, {{r + .04, 2.6}, {r + .04, 3.1}}, round, {Paint, look::WHITE});
			b.Cylinder({3.4, 0, 2.2}, {5.6, 0, 5}, .9, .45, 8, {Paint, c});
			const P3 handle[] = {{-3.6, 0, 4.4}, {-5.2, 0, 4.6}, {-5.7, 0, 3.4}, {-5, 0, 2.2}, {-3.7, 0, 1.9}};
			for (int i = 0; i < 4; i++) b.Beam(handle[i], handle[i + 1], .5, .5, {Paint, c});
			door({0, -3.55, .2}, d);
			for (double x : {-1.9, 1.9}) window({x, -3.5, 3.9}, .9);
			return true;
		}
		case 78: { // Pig that saves money.
			const Finish pig{Paint, {.97, .68, .72}};
			b.Ball({0, .3, 3.2}, {5, 3.6, 2.9}, round, pig);
			for (double x : {-2.6, 2.6}) for (double y : {-1.4, 2.0}) b.Cylinder({x, y, -1}, {x, y, 1.8}, .8, 1, 8, pig);
			b.Cylinder({4.6, .3, 3.4}, {6.1, .3, 3.4}, 1.2, 1.1, round, pig);
			for (double y : {-.1, .7}) b.Box({-.14, 0, -.2}, {.14, .04, .2}, {Paint, look::DARK}, "b", {6.1, y, 3.4}, AWAY);
			for (double y : {-1.2, 1.8}) b.Spire(3, y, .6, 5.2, 6.7, pig, 4);
			b.Block({-1.2, .1, 6.02}, {1.2, .5, 6.16}, {Paint, look::DARK}, "d");
			b.Cylinder({.2, .3, 6}, {.2, .34, 7.4}, .1, .1, 4, pig);
			b.Cylinder({0, .15, 6.8}, {0, .45, 6.8}, .8, .8, round, {Paint, GOLD});
			door({0, -3.1, .4}, d);
			for (double x : {-2, 2}) window({x, -2.95, 3.6}, .9);
			return true;
		}
		default: return false;
	}
}

} // namespace

/** Style of a kind of small house, or nothing for large buildings. */
static std::optional<HomeStyle> HomeStyleOf(uint8_t type)
{
	const std::vector<Finish> wooden{{Slate, {}}, {Boards, look::TIMBERS[0]}, {Boards, look::TIMBERS[2]}};
	HomeStyle s;
	switch (type) {
		case 21: s.schemes = {{Stone, Stone}, {Stone, Plaster, true}, {Plaster, Plaster, true}, {Stone, Plaster}}; return s; // Old houses.
		case 22: s.schemes = {{Stone, Stone}, {Plaster, Plaster}, {BrickRed, BrickRed}}; s.floors = 1; s.low_pitch = 50; s.high_pitch = 56; s.roofs = {{Boards, {.86, .72, .46}}, {Slate, {}}, {Clay, {}}}; return s;
		case 23: s.schemes = {{BrickRed, Plaster, true}, {BrickRed, BrickRed}, {Plaster, Plaster}, {BrickBuff, Boards}, {Stone, Boards}, {BrickBuff, BrickBuff}, {BrickRed, Plaster}}; return s;
		case 33: s.schemes = {{Boards, Boards}, {Stone, Boards}}; s.floors = 1; s.roofs = wooden; return s; // Timber cottages.
		case 35: s.schemes = {{Boards, Boards}, {Stone, Boards}, {Boards, Plaster, true}}; s.roofs = wooden; return s;
		case 36: s.schemes = {{Boards, Boards}, {Stone, Boards}}; s.wall = {Boards, look::TIMBERS[2]}; s.roofs = wooden; s.storey = 2.4; return s; // Log houses.
		case 40: s.schemes = {{Boards, Boards}}; s.wall = {Boards, look::TIMBERS[0]}; s.floors = 1; s.roofs = wooden; return s;
		case 43: s.schemes = {{Stone, Boards}, {Plaster, Boards}, {Stone, Plaster, true}}; s.low_pitch = 56; s.high_pitch = 62; s.roofs = wooden; return s;
		case 49: s.schemes = {{Plaster, Plaster}}; s.wall = {Plaster, {.93, .68, .48}}; s.low_pitch = 20; s.high_pitch = 26; s.roofs = {{Clay, {}}}; s.storey = 2.4; s.chimney = false; return s;
		case 51: s.schemes = {{Plaster, Plaster}}; s.wall = {Plaster, look::WHITE}; s.low_pitch = 22; s.high_pitch = 30; s.roofs = {{Clay, {}}, {Slate, {}}}; s.chimney = false; return s;
		case 52: s.schemes = {{Boards, Boards}, {Plaster, Plaster}}; s.wall = {Boards, {.85, .68, .45}}; s.floors = 1; s.storey = 2.3; s.wings = s.chimney = false; s.low_pitch = 44; s.high_pitch = 50; s.roofs = {{Boards, {.88, .76, .48}}}; return s;
		case 55: s.schemes = {{Boards, Boards}, {Plaster, Boards}}; s.verandah = true; s.wings = false; s.low_pitch = 28; s.high_pitch = 34; return s;
		case 64: case 65: case 66: case 67: { // Dolls' houses.
			const Tint c = std::array{TOYS[0], TOYS[1], TOYS[3], TOYS[2]}[type - 64];
			s.schemes = {{Boards, Boards}, {Boards, Plaster, true}};
			s.wall = {Boards, c};
			s.roofs = {{Clay, {}}, {Slate, {}}, {Boards, look::PAINTS[5]}};
			return s;
		}
		default: return std::nullopt;
	}
}

static void AddBuilding(Works &w, uint8_t type)
{
	const double hx = w.hx, hy = w.hy, h = GetHouseSpec(type).height;
	Builder &b = w.b;
	b.flowers = w.plan.Between(0, .25);
	Volume v;
	v.low = {-hx + .1, -hy + .6, 0};
	v.high = {hx - .1, hy - .2, h};
	/** Another volume on top, smaller on all sides. */
	auto upper = [&](double top, double in, Crown crown) {
		v.low = {v.low.x + in, v.low.y + in, v.high.z + .2};
		v.high = {v.high.x - in, v.high.y - in, top};
		v.crown = crown;
		w.Add(v);
	};
	auto office = [&](Finish wall, Glazing glazing, Tint frame) { v.wall = wall; v.glazing = glazing; v.frame = frame; v.street = Street::Lobby; v.storey = 3.5; v.bay = 2.7; v.cornice = false; };
	const Finish concrete{Concrete, {.98, .95, .90}}, white{Plaster, look::WHITE}, granite{Stone, {.86, .84, .88}};
	const Tint metal = w.Any(look::PAINTS);

	switch (type) {
		case 0: case 9:
			b.Block({-hx, -hy, -1.2}, {hx, hy, .1}, {Paving, {}}, "d");
			w.Statue({}, h, type == 9 && w.Chance(.6));
			for (double x : {-1.0, 1.0}) { b.Bush({x * (hx - .7), hy - .7, .1}, .8); w.Bench({x * (hx - 1.0), -hy + 1.1, .1}, true); }
			break;
		case 1: // Office tower on a wide foot.
			office(concrete, Glazing::Bands, metal);
			v.high.z = 7.4;
			v.crown = Crown::Garden;
			w.Add(v);
			upper(h, 1.4, Crown::Parapet);
			break;
		case 2: v.wall = w.Brick(); v.street = Street::Shops; v.storey = 3.4; v.quoins = w.Chance(.6); v.crown = w.Chance(.4) ? Crown::Hip : Crown::Parapet; w.Add(v); break;
		case 3: v.wall = w.Chance(.5) ? w.Brick() : w.Stucco(); v.foot = v.wall; v.ground = 3.3; v.balcony = w.Chance(.5) ? Balcony::Square : Balcony::French; v.crown = w.Chance(.5) ? Crown::Hip : Crown::Garden; v.roof = {Clay, {}}; b.flowers = .4; w.Add(v); break;
		case 4: w.Church({w.Chance(.7) ? Stone : BrickRed, {}}, {w.Chance(.5) ? Slate : Clay, {}}, w.Chance(.4) ? COPPER : PLAIN, false); break;
		case 5: // Grand offices, in three steps.
			office({Stone, {}}, Glazing::Modern, metal);
			v.band = look::STONE;
			v.cornice = true;
			v.high.z = h * .45;
			v.crown = Crown::Garden;
			w.Add(v);
			upper(h * .78, 1.3, Crown::Garden);
			upper(h, 1.3, Crown::None);
			b.Spire(0, (v.low.y + v.high.y) / 2, std::min(v.high.x, (v.high.y - v.low.y) / 2) + .1, h, h + 5, {Paint, COPPER});
			break;
		case 6: { // Curved offices: a glass drum on a square foot.
			office(white, Glazing::Curtain, GLASS_FRAME);
			v.high.z = 5;
			v.ground = 4.8;
			v.crown = Crown::Garden;
			w.Add(v);
			const double r = std::min(hx, hy) - 1.1;
			w.Drum({}, r, 5.2, h * .72, white, metal, 3.5, true);
			b.Turned({0, 0, h * .72}, {{r + .2, -.2}, {r + .2, .5}, {0, .5}}, 12, {Concrete, look::WHITE});
			w.Drum({}, r - 1.4, h * .72 + .5, h, white, metal, 3.5, true);
			b.Turned({0, 0, h}, {{r - 1.2, -.2}, {r - 1.2, .4}, {0, .4}}, 12, {Concrete, look::WHITE});
			b.Cylinder({0, 0, h}, {0, 0, h + 5}, .15, .04, 6, {Paint, STEEL});
			break;
		}
		case 7: w.TownRow(); break;
		case 8: case 45: { // Hotels.
			v.wall = type == 45 ? Finish{Boards, look::TIMBERS[2]} : w.Chance(.5) ? w.Brick() : w.Stucco();
			v.street = Street::Lobby;
			v.balcony = type == 45 ? Balcony::Square : Balcony::French;
			v.crown = type == 45 ? Crown::Hip : Crown::Mansard;
			v.quoins = type == 8;
			b.flowers = .4;
			b.shutters = type == 45 ? std::optional(look::PAINTS[3]) : std::nullopt;
			v.high.z = h - (type == 45 ? 3 : 2);
			w.Add(v);
			w.AddSign({0, v.low.y, v.ground + .3}, RIGHT, 6, .8, SHOPS[w.plan.Pick(3)]);
			for (double x : {-1.0, 1.0}) w.Flag({x * (hx - 1.5), v.low.y + .3, h - 1.6}, 4);
			break;
		}
		case 10: w.Fountain(); break;
		case 11: w.Park(false); break;
		case 12: w.Park(true); break;
		case 13: v.wall = {Stone, {}}; v.band = look::STONE; v.street = Street::Lobby; v.crown = Crown::Mansard; v.roof = {Paint, COPPER}; v.storey = 3.4; v.high.z = h - 2.2; w.Add(v); break;
		case 14: v.wall = w.Brick(); v.street = Street::Shops; v.quoins = true; v.crown = Crown::Mansard; v.storey = 2.95; v.high.z = h - 1; w.Add(v); break;
		case 15: { // High street: narrow fronts side by side, each with its own gable.
			const double width = 2 * hx - .2;
			for (int i = 0; i < 2; i++) {
				Volume n = v;
				n.low.x = -hx + .1 + width / 2 * i;
				n.high.x = n.low.x + width / 2;
				n.high.z = h - w.plan.Between(2.6, 4.2);
				n.wall = i == 0 ? w.Brick() : w.Stucco();
				n.street = Street::Shops;
				n.storey = 2.9;
				n.bay = 2.2;
				n.crown = w.Chance(.7) ? Crown::Stepped : Crown::Mansard;
				n.roof = {Clay, {}};
				w.Add(n);
			}
			break;
		}
		case 16: v.wall = w.Stucco(); v.street = Street::Arcade; v.glazing = Glazing::Round; v.crown = Crown::Hip; v.roof = {Clay, {}}; v.balcony = Balcony::French; v.high.z = h - 1; b.flowers = .4; w.Add(v); break;
		case 17: office(white, Glazing::Curtain, GLASS_FRAME); v.crown = Crown::Garden; w.Add(v); break;
		case 18: w.Storehouse(); break;
		case 19: { // Terraced offices: each part steps back from the street.
			office(w.Stucco(), Glazing::Modern, metal);
			for (int i = 0; i < 4; i++) {
				Volume n = v;
				n.low.z = i == 0 ? 0 : h * i / 4 + .2;
				n.low.y = v.low.y + i * 2.2;
				n.high.z = h * (i + 1) / 4;
				n.crown = i == 3 ? Crown::Parapet : Crown::Garden;
				w.Add(n);
			}
			break;
		}
		case 20: w.Stadium(false); break;
		case 29: w.Stadium(true); break;
		case 24: { // Flats in the plain style of 1935.
			v.wall = w.Stucco();
			v.foot = w.Brick();
			v.ground = 3.3;
			v.balcony = Balcony::Round;
			v.glazing = Glazing::Modern;
			v.frame = look::PAINTS[w.plan.Pick(5)];
			v.low.y += .9;
			v.high.z = h - .6;
			v.bay = 3.1;
			w.Add(v);
			const double g = v.low.y - .95; // Glazed stairs.
			Opening tall;
			tall.frame = v.frame;
			tall.sill = tall.head = tall.dress = false;
			tall.rows = 4;
			b.Body({-1.15, g, 0}, {1.15, g + 3, h + 1.3}, v.wall, w.Doors(2.3, v.frame) + Row(1, 2.3, 3.5, 1.3, 2.3, tall) + Row(1, 2.3, 6.5, 1.3, 2.3, tall) + Row(1, 2.3, 9.5, 1.3, 2.3, tall) + Row(1, 2.3, 12.5, 1.3, 2.3, tall));
			b.Block({-1.3, g - .15, h + 1.3}, {1.3, g + 3.15, h + 1.5}, white);
			b.Foot(w.place, -1.15, 1.15, g, g + 1);
			break;
		}
		case 25: office(w.Chance(.5) ? concrete : w.Stucco(), Glazing::Modern, metal); v.bay = 2.2; w.Add(v); b.Cylinder({1, 1, h}, {1, 1, h + 6}, .15, .04, 6, {Paint, RED}); break;
		case 26: { // Old department store with a dome at the corner.
			v.wall = {Stone, {}};
			v.band = look::STONE;
			v.street = Street::Shops;
			v.glazing = Glazing::Round;
			v.storey = 3.6;
			v.high.z = h - 2.5;
			w.Add(v);
			const P3 c{-hx + 2.4, v.low.y + 2.3, v.high.z};
			w.Drum(c, 2.3, c.z, c.z + 2.6, {Stone, {}}, look::WHITE, 2.6, false);
			b.Turned(c + UP * 2.6, {{2.6, 0}, {2.5, .3}, {2.2, 1.4}, {1.2, 2.5}, {.3, 2.9}, {.25, 3.6}, {0, 4.2}}, b.Near() ? 12 : 8, {Paint, COPPER});
			break;
		}
		case 27: { // Department store.
			v.wall = white;
			v.street = Street::Shops;
			v.glazing = Glazing::Bands;
			v.storey = 3.8;
			v.bay = 2.7;
			v.cornice = false;
			v.crown = Crown::Garden;
			w.Add(v);
			b.Block({-hx + 1, v.low.y - .5, 5}, {-hx + 2.6, v.low.y, h + 2}, {Paint, SHOPS[w.plan.Pick(5)]});
			break;
		}
		case 28: w.Theatre(); break;
		case 30: office(white, Glazing::Curtain, metal); v.high.z = h * .7; v.crown = Crown::Garden; w.Add(v); upper(h, 1.6, Crown::Garden); break;
		case 31: w.Cinema(); break;
		case 32: w.ShoppingCentre(); break;
		case 34: v.wall = {Boards, w.Any(look::PAINTS)}; v.foot = {Stone, {}}; v.crown = Crown::Hip; v.balcony = Balcony::Square; v.high.z = h - 1.5; b.shutters = look::WHITE; b.flowers = .5; w.Add(v); break;
		case 37: office(granite, Glazing::Modern, look::WHITE); v.cornice = true; w.Add(v); break;
		case 38: office(granite, Glazing::Modern, look::WHITE); v.crown = Crown::Mansard; v.roof = {Paint, COPPER}; v.high.z = h - 2.2; v.cornice = true; w.Add(v); break;
		case 39: office(granite, Glazing::Bands, look::WHITE); v.high.z = h * .3; v.crown = Crown::Garden; w.Add(v); upper(h * .85, 1.2, Crown::Garden); upper(h, 1.4, Crown::None); b.Spire(0, (v.low.y + v.high.y) / 2, std::min(v.high.x, (v.high.y - v.low.y) / 2), h, h + 4, {Paint, COPPER}); break;
		case 41: v.wall = {Boards, w.Any(look::PAINTS)}; v.foot = v.wall; v.street = Street::Shops; v.crown = w.Chance(.5) ? Crown::Stepped : Crown::Hip; v.high.z = h - 1.2; v.roof = {w.Chance(.5) ? Slate : Clay, {}}; b.flowers = .6; w.Add(v); break;
		case 42: w.Church({Boards, w.Chance(.6) ? look::WHITE : look::PAINTS[1]}, {Slate, {}}, PLAIN, false); break;
		case 44: v.wall = {Stone, {}}; v.band = look::STONE; v.street = Street::Shops; v.crown = Crown::Stepped; v.high.z = h - 3; w.Add(v); break;
		case 46: v.wall = w.Stucco(); v.street = Street::Shops; v.glazing = Glazing::Modern; v.crown = Crown::Garden; v.balcony = Balcony::None; w.Add(v); break;
		case 47: office({Paint, STEEL}, Glazing::Curtain, look::DARK); w.Add(v); break;
		case 48: office(concrete, Glazing::Bands, metal); v.high.z = h * .8; v.crown = Crown::Garden; w.Add(v); upper(h, 2, Crown::Parapet); break;
		case 50: { // Houses around a yard.
			const Finish clay{Plaster, w.Chance(.5) ? Tint{.95, .76, .56} : look::WHITE};
			b.shutters = w.Any(look::PAINTS);
			b.flowers = .5;
			const double t = 3.4;
			const Openings plain = Row(3, 2 * hx - .4, .95, 1, 1.25), door = w.Doors(4, w.Any(look::DOORS), 2.4);
			b.Body({-hx + .2, hy - t - .3, 0}, {hx - .2, hy - .3, t}, clay, plain, {}, plain);
			w.FlatRoof({-hx + .2, hy - t - .3, 0}, {hx - .2, hy - .3, t}, clay.tint, false);
			for (double s : {-1.0, 1.0}) {
				const double a = s < 0 ? -hx + .2 : hx - t - .2;
				b.Body({a, -hy + .8, 0}, {a + t, hy - t - .3, t - .5}, clay, Row(1, t, .95, 1.1, 1.25), Row(2, 2 * hy - t - 1.1, .95, 1, 1.2), {}, Row(2, 2 * hy - t - 1.1, .95, 1, 1.2));
				w.FlatRoof({a, -hy + .8, 0}, {a + t, hy - t - .3, t - .5}, clay.tint, false);
				b.Foot(w.place, a, a + t, -hy + .8, hy - t - .3);
			}
			b.Foot(w.place, -hx + .2, hx - .2, hy - t - .3, hy - .3);
			const double inner = hx - t - .2;
			b.Block({-inner, -hy + .9, -1}, {inner, hy - t - .3, .08}, {Paving, {}}, "d");
			Opening gate;
			gate.door = true;
			gate.width = 1.6;
			gate.height = 2.2;
			gate.x = inner - .8;
			gate.z = .1;
			gate.leaf = w.Any(look::DOORS);
			b.Body({-inner, -hy + .9, 0}, {inner, -hy + 1.3, 2.6}, clay, {gate});
			b.Block({-inner, -hy + .8, 2.6}, {inner, -hy + 1.4, 2.85}, {Clay, {}});
			b.Tree({0, 0, 0}, .5);
			break;
		}
		case 53: case 56: case 57: case 59: // Flats in the sun.
			v.wall = type == 59 ? Finish{Plaster, {.95, .76, .56}} : w.Stucco();
			v.foot = v.wall;
			v.ground = 3.4;
			v.balcony = type == 53 ? Balcony::Square : type == 56 ? Balcony::Round : type == 57 ? Balcony::Square : Balcony::French;
			v.glazing = type == 59 ? Glazing::Round : Glazing::Modern;
			v.crown = type == 59 ? Crown::Hip : Crown::Garden;
			v.roof = {Clay, {}};
			v.low.y += .5;
			if (type == 59) v.high.z -= 1.5;
			b.flowers = .4;
			b.shutters = type == 59 ? std::optional(w.Any(look::PAINTS)) : std::nullopt;
			w.Add(v);
			break;
		case 54: w.Church(white, {Clay, {}}, look::WHITE, true); break;
		case 58: // Twin towers.
			for (double s : {-1.0, 1.0}) {
				Volume n = v;
				v = n;
				office(white, Glazing::Curtain, GLASS_FRAME);
				v.low.x = s < 0 ? -hx + .2 : 1.8;
				v.high.x = s < 0 ? -1.8 : hx - .2;
				v.high.z = h - (s > 0 ? 3.5 : 0);
				v.crown = Crown::Garden;
				w.Add(v);
				v = n;
			}
			b.Block({-1.8, -2, h * .55}, {1.8, 1.5, h * .55 + 2.8}, {Paint, {.70, .87, .92}});
			break;
		case 60: office(w.Stucco(), Glazing::Bands, metal); v.high.z = h * .8; v.crown = Crown::Garden; w.Add(v); upper(h, 1.5, Crown::Garden); break;
		default:
			if (w.Toy(type, h)) break;
			v.wall = w.Brick(); // New kinds look like offices until they have their own rules.
			w.Add(v);
			break;
	}
}

Model BuildHouse(uint8_t type, uint64_t seed, const Place &place, Detail detail)
{
	Builder b(detail, seed);
	b.snow = place.snow;
	if (const std::optional<HomeStyle> style = HomeStyleOf(type)) {
		AddHome(b, seed, place, *style);
	} else {
		Works works(b, seed, place);
		AddBuilding(works, type);
	}
	return std::move(b.model);
}

/* ---- In the world. ---- */

uint64_t SeedOf(const House &house)
{
	/* Only from what the save holds, so that a house stays the same after loading. */
	const auto part = [](double v) { return static_cast<uint64_t>(static_cast<int64_t>(std::floor(v * 4))); };
	uint64_t h = uint64_t{house.type} << 8 | house.variant;
	for (uint64_t v : {part(house.pos.x), part(house.pos.z)}) h = (h ^ v) * 0xBF58476D1CE4E5B9ull, h ^= h >> 31;
	return h;
}

Place PlaceOf(const World &world, const House &house)
{
	const Vec2 half = GetHouseSpec(house.type).half_size, along = FromHeading(house.heading), back = LeftOf(along);
	Place place;
	place.half_x = half.x;
	place.half_y = half.z;
	place.ground = [&world, pos = house.pos, along, back, height = house.height](double x, double y) { return world.Ground().PeekHeightAt(pos + along * x + back * y) - height; };
	const Land &land = world.GetLand();
	place.snow = land.GetClimate() == Climate::Arctic && house.height > land.SnowLine();
	for (double side : {-1.0, 1.0}) {
		const Vec2 middle = house.pos + along * (side * (half.x + 2));
		const Vec2 reach{20, 20};
		for (HouseID id : world.HousesNear(middle - reach, middle + reach)) {
			const House &other = world.Houses().at(id);
			if (other.pos == house.pos || GetHouseSpec(other.type).height < 4.5) continue;
			if (DistanceToBox(middle, other.pos, other.heading, GetHouseSpec(other.type).half_size) > 1.5) continue;
			(side < 0 ? place.left : place.right) = true;
			break;
		}
	}
	return place;
}

Model BuildHouse(const World &world, const House &house, Detail detail)
{
	return BuildHouse(house.type, SeedOf(house), PlaceOf(world, house), detail);
}

} // namespace rf::art
