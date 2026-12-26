/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file industries.cpp Rules for each kind of building in src/sim/industry_sites.cpp, and for landmarks. */

#include "houses.h"
#include "industries.h"

#include "sim/world.h"

namespace rf::art {

using enum Material;

namespace {

using Motion = Piece::Motion;

constexpr Tint GOLD{.95, .75, .35}, COPPER{.45, .72, .62}, RED{.85, .22, .17}, STEEL{.72, .76, .78}, RUST{.72, .40, .27}, WATER{.45, .74, .86}, IRON{.34, .37, .41}, TIMBER{.62, .45, .32}, CREAM{.98, .92, .78};
constexpr Tint TOYS[] = {{.90, .25, .22}, {.25, .50, .85}, {.98, .80, .25}, {.35, .70, .38}, {.95, .55, .75}, {.97, .55, .22}};

enum class Top { SawTooth, Lantern, Gables, Barrel, Flat };

/** What the buildings of one kind of industry have in common. */
struct Style {
	Finish wall, roof;
	Tint accent;  ///< Doors, machines and signs.
	Top top = Top::Lantern;
	Tint cargo = TIMBER; ///< In heaps, tanks and crates.
	bool toy = false;
};

const Style &StyleOf(IndustryKind kind)
{
	constexpr Tint RED_BARN{.80, .30, .24}, OCHRE{.98, .80, .50}, ROSE{.98, .74, .62}, TEAL{.20, .50, .54}, PINK{.99, .72, .80}, MINT{.68, .90, .78}, SKY{.62, .82, .95}, LEMON{1, .90, .55};
	constexpr Tint PEAR{.72, .80, .35}, COAL{.24, .27, .35};
	static const Style styles[] = {
		{{Boards, RED_BARN}, {Slate, {}}, look::WHITE, Top::Gables, {.95, .82, .45}},          // Farm
		{{BrickRed, {}}, {Slate, {}}, TEAL, Top::Gables},                                    // Mill
		{{BrickRed, {}}, {Slate, {}}, TEAL, Top::Lantern, COAL},                             // CoalMine
		{{BrickBuff, {}}, {Slate, {}}, {.70, .30, .22}, Top::Lantern, COAL},                 // PowerStation
		{{Boards, {.86, .66, .44}}, {Clay, {}}, {.33, .52, .40}, Top::Lantern},              // Sawmill
		{{Boards, {.74, .54, .38}}, {Clay, {}}, {.33, .52, .40}, Top::Gables},               // Forest
		{{Plaster, CREAM}, {Paint, {.40, .58, .66}}, {.93, .55, .25}, Top::Barrel, {.96, .95, .90}}, // OilRefinery
		{{Paint, {.95, .72, .28}}, {Paint, STEEL}, RED, Top::Flat},                          // OilRig
		{{BrickRed, {}}, {Slate, {}}, {.92, .66, .28}, Top::SawTooth},                       // Factory
		{{BrickRed, {.82, .80, .82}}, {Slate, {}}, {.93, .50, .20}, Top::Lantern, {.50, .46, .44}}, // SteelMill
		{{Boards, TIMBER}, {Clay, {}}, {.90, .38, .20}, Top::Gables, {.80, .84, .82}},         // OilWells
		{{Stone, {}}, {Paint, COPPER}, GOLD, Top::Flat},                                     // Bank
		{{BrickRed, {.95, .86, .80}}, {Clay, {.9, .85, .85}}, {.28, .45, .52}, Top::Lantern, RUST}, // IronOreMine
		{{Plaster, OCHRE}, {Clay, {}}, {.35, .55, .38}, Top::Gables, {.90, .92, .92}},         // FoodPlant
		{{BrickBuff, {}}, {Slate, {}}, TEAL, Top::SawTooth, {.93, .90, .80}},                // PaperMill
		{{BrickRed, {}}, {Slate, {}}, {.24, .32, .46}, Top::SawTooth, look::WHITE},          // PrintingWorks
		{{Boards, {.80, .60, .42}}, {Slate, {}}, {.80, .58, .22}, Top::Lantern, {.86, .76, .56}}, // GoldMine
		{{Stone, {}}, {Paint, COPPER}, GOLD, Top::Flat},                                     // GoldBank
		{{Boards, {.93, .80, .55}}, {Clay, {}}, {.24, .52, .50}, Top::Gables, LEMON},        // TropicFarm
		{{Boards, {.60, .80, .72}}, {Clay, {}}, {.96, .62, .30}, Top::Gables, {.98, .62, .22}}, // FruitPlantation
		{{Boards, {.90, .84, .66}}, {Clay, {}}, {.36, .50, .36}, Top::Gables, look::WHITE},  // RubberPlantation
		{{Plaster, ROSE}, {Clay, {}}, TEAL, Top::Lantern, {.52, .66, .52}},                  // CopperMine
		{{Plaster, CREAM}, {Clay, {}}, {.25, .42, .62}, Top::Flat, {.62, .64, .70}},         // DiamondMine
		{{Plaster, {.86, .93, .92}}, {Clay, {}}, {.22, .50, .70}, Top::Gables, WATER},       // WaterSupply
		{{Plaster, OCHRE}, {Clay, {}}, TEAL, Top::SawTooth},                                 // TropicFactory
		{{Plaster, ROSE}, {Clay, {}}, {.35, .55, .38}, Top::Gables, {.90, .92, .92}},          // TropicFoodPlant
		{{Plaster, look::STONE}, {Clay, {}}, GOLD, Top::Flat},                               // DiamondBank
		{{Boards, TIMBER}, {Clay, {}}, {.22, .50, .70}, Top::Flat, WATER},                   // WaterTower
		{{Boards, {.86, .66, .44}}, {Clay, {}}, {.24, .52, .50}, Top::Lantern},              // LumberMill
		{{Boards, PINK}, {Paint, look::WHITE}, TOYS[1], Top::Gables, PINK, true},                      // CandyflossForest
		{{Plaster, PINK}, {Paint, look::WHITE}, TOYS[0], Top::Barrel, LEMON, true},          // SweetFactory
		{{Boards, MINT}, {Paint, TOYS[1]}, TOYS[5], Top::Gables, GOLD, true},                // BatteryFarm
		{{Plaster, LEMON}, {Paint, TOYS[0]}, TOYS[0], Top::Barrel, {.46, .20, .14}, true},   // ColaWells
		{{Plaster, SKY}, {Paint, TOYS[0]}, TOYS[2], Top::Gables, TOYS[2], true},             // ToyShop
		{{Paint, TOYS[2]}, {Paint, TOYS[1]}, TOYS[0], Top::SawTooth, TOYS[3], true},         // ToyFactory
		{{Plaster, SKY}, {Paint, TOYS[4]}, TOYS[5], Top::Gables, TOYS[1], true},             // PlasticFountains
		{{Plaster, MINT}, {Paint, TOYS[5]}, TOYS[3], Top::Barrel, PEAR, true},               // FizzyDrinkFactory
		{{Plaster, SKY}, {Paint, look::WHITE}, TOYS[4], Top::Barrel, {.80, .92, .98}, true}, // BubbleGenerator
		{{Plaster, LEMON}, {Paint, {.62, .36, .20}}, TOYS[5], Top::Lantern, {.80, .48, .22}, true}, // ToffeeQuarry
		{{Plaster, look::WHITE}, {Paint, TOYS[4]}, TOYS[1], Top::Lantern, {.98, .97, .97}, true}, // SugarMine
		{{BrickRed, {}}, {Slate, {}}, TEAL, Top::Gables},                                    // None: landmarks and headquarters.
	};
	static_assert(std::size(styles) == INDUSTRY_KINDS + 1);
	return styles[std::min(static_cast<size_t>(kind), INDUSTRY_KINDS)];
}

/** One building of an industry from one seed. */
class Plant {
public:
	Plant(Builder &b, IndustryKind kind, const Building &building, uint64_t seed, const Place &place) :
		b(b), kind(kind), s(StyleOf(kind)), role(building.name), plan(seed * 0xA24BAED4963EE407ull | 1), place(place), hx(place.half_x), hy(place.half_y), h(building.height) {}

	void Add(BuildingKind building);

private:
	Builder &b;
	const IndustryKind kind;
	const Style &s;
	const std::string &role; ///< Name of the building, which ends in what it is for.
	Dice plan;
	const Place &place;
	const double hx, hy, h;

	bool Is(const char *word) const { return this->role.find(word) != std::string::npos; }
	bool Chance(double p) { return this->plan.Next() < p; }
	template <typename T, size_t N> const T &Any(const T (&list)[N]) { return list[this->plan.Pick(N)]; }
	int Round(int near, int middle, int far) const { return b.Near() ? near : b.Far() ? far : middle; }
	P3 Ground(double x, double y) const { return {x, y, this->place.Ground(x, y)}; }

	/* Parts of machines. */
	void Drum(P3 from, P3 to, double r, int sides, Finish f);
	void Wheel(P3 middle, P3 axis, double r, int spokes, Tint colour, double thick = .14);
	void Lattice(P3 foot, double half, double top, double height, int panels, double beam, Tint colour);
	void Stairs(P3 foot, double r, double height, Tint colour);
	void Ladder(P3 foot, P3 out, double height, Tint colour);
	void Ring(P3 middle, double r, Tint colour);
	void Sign(P3 at, P3 u, double width, double height, Tint colour);
	void Sweet(P3 foot, double r, double stick, Tint colour, double period);
	void Key(P3 at, P3 out, double size, Tint colour);

	/* Things beside buildings. */
	void Yard(bool paved);
	void Goods(double x0, double x1, double y, double z);
	void WindPump(P3 foot, double height);

	/* Halls. */
	Openings Side(double width, double high, bool doors, int &bays);
	void Shell(double x0, double x1, double y0, double y1, double high, Top top, bool doors);
	double Roof(double x0, double x1, double y0, double y1, double high, Top top);
	void Hall();
	void Breaker();
	void Shed();
	void Barn();
	void Warehouse();
	void ToyShop();
	void Mill();
	void Cabin();
	void House();
	void Bank();
	void Headquarters();

	/* Machines. */
	void Headframe();
	void Heap();
	void Chimney();
	void Flare();
	void CoolingTower();
	void Tank();
	void Basin();
	void Fountain();
	void Column();
	void WaterTower();
	void Furnace();
	void PumpJack();
	void LogPile();
	void Silo();
	void Rig();
	void Lighthouse();
	void Transmitter();
};

/* ---- Parts of machines. ---- */

/** Cylinder that is closed on both sides. */
void Plant::Drum(P3 from, P3 to, double r, int sides, Finish f)
{
	const P3 middle = (from + to) * .5;
	b.Cylinder(middle, to, r, r, sides, f);
	b.Cylinder(middle, from, r, r, sides, f);
}

void Plant::Wheel(P3 c, P3 axis, double r, int spokes, Tint colour, double thick)
{
	const P3 a = Unit(axis), u = Unit(Cross(std::abs(a.z) < .9 ? UP : RIGHT, a)), v = Cross(a, u);
	const int sides = this->Round(18, 10, 6);
	auto at = [&](double k, int n, double q) { const double t = 2 * PI * k / n; return c + u * (q * std::cos(t)) + v * (q * std::sin(t)); };
	const Finish f{Paint, colour};
	for (int i = 0; i < sides; i++) b.Beam(at(i, sides, r), at(i + 1, sides, r), thick, thick, f);
	for (int i = 0; i < (b.Far() ? spokes / 2 : spokes); i++) b.Beam(c, at(i, b.Far() ? spokes / 2 : spokes, r), thick * .6, thick * .6, f);
	this->Drum(c - a * (thick * 1.2), c + a * (thick * 1.2), r * .16, this->Round(8, 6, 4), {Paint, look::DARK});
}

/** Tower of beams that gets narrower. */
void Plant::Lattice(P3 foot, double half, double top, double height, int panels, double beam, Tint colour)
{
	if (b.Far()) panels = std::max(1, panels / 3);
	const Finish f{Paint, colour};
	auto corner = [&](int i, double t) {
		const double w = half + (top - half) * t;
		return foot + P3{(i == 0 || i == 3 ? -1 : 1) * w, (i < 2 ? -1 : 1) * w, height * t};
	};
	for (int i = 0; i < 4; i++) {
		const int j = (i + 1) % 4;
		b.Beam(corner(i, 0) - UP * .6, corner(i, 1), beam, beam, f);
		for (int k = 0; k < panels; k++) {
			const double t0 = static_cast<double>(k) / panels, t1 = static_cast<double>(k + 1) / panels;
			b.Beam(corner(i, t1), corner(j, t1), beam * .7, beam * .7, f);
			if (k % 2 == 0 || b.Near()) b.Beam(corner(i, t0), corner(j, t1), beam * .5, beam * .5, f);
			if (k % 2 == 1 || b.Near()) b.Beam(corner(j, t0), corner(i, t1), beam * .5, beam * .5, f);
		}
	}
}

/** Stairs that wind around a tank. */
void Plant::Stairs(P3 foot, double r, double height, Tint colour)
{
	if (b.Far()) return;
	const int steps = b.Near() ? static_cast<int>(height / .32) : 6;
	const double start = -PI / 2 - .3, turn = std::min(4.5, height * 1.5 / r);
	auto at = [&](double k, double q) { const double a = start + turn * k / steps; return foot + P3{q * std::cos(a), q * std::sin(a), height * k / steps}; };
	for (int i = 0; b.Near() && i < steps; i++) b.Beam(at(i + .5, r), at(i + .5, r + .75), .34, .06, {Paint, colour});
	const int rails = b.Near() ? steps / 3 : steps;
	for (int i = 0; i < rails; i++) {
		const double p = static_cast<double>(i) * steps / rails, q = static_cast<double>(i + 1) * steps / rails;
		b.Beam(at(p, r + .78) - UP * .1, at(q, r + .78) - UP * .1, .08, .2, {Paint, colour});
		if (!b.Near()) continue;
		b.Beam(at(p, r + .78) + UP * .9, at(q, r + .78) + UP * .9, .05, .05, {Paint, colour});
		b.Beam(at(p, r + .78), at(p, r + .78) + UP * .9, .04, .04, {Paint, colour});
	}
}

void Plant::Ladder(P3 foot, P3 out, double height, Tint colour)
{
	if (!b.Near()) return;
	const P3 side = Unit(Cross(out, UP)) * .22, o = foot + out * .15;
	for (double k : {-1.0, 1.0}) b.Beam(o + side * k, o + side * k + UP * height, .05, .05, {Paint, colour});
	const int rungs = std::min(40, static_cast<int>(height / .4));
	for (int i = 1; i < rungs; i++) b.Beam(o - side + UP * (height * i / rungs), o + side + UP * (height * i / rungs), .035, .035, {Paint, colour});
}

/** Gallery with a railing around a tower. */
void Plant::Ring(P3 c, double r, Tint colour)
{
	const int sides = this->Round(14, 8, 6);
	b.Turned(c, {{r * .5, -.12}, {r, -.12}, {r, .05}, {r * .5, .05}}, sides, {Paint, colour});
	if (!b.Near()) return;
	auto at = [&](int i) { const double a = 2 * PI * i / sides; return c + P3{(r - .05) * std::cos(a), (r - .05) * std::sin(a), 0}; };
	for (int i = 0; i < sides; i++) {
		b.Beam(at(i), at(i) + UP * .95, .05, .05, {Paint, GOLD});
		b.Beam(at(i) + UP * .95, at(i + 1) + UP * .95, .05, .05, {Paint, GOLD});
	}
}

void Plant::Sign(P3 at, P3 u, double width, double height, Tint colour)
{
	b.Box({-width / 2, 0, 0}, {width / 2, .16, height}, {Paint, colour}, b.Far() ? "btdlr" : "b", at, u);
	if (!b.Near()) return;
	b.Box({-width / 2 + .1, .16, .1}, {width / 2 - .1, .18, height - .1}, {Paint, colour * .82}, "b", at, u);
	const int count = static_cast<int>((width - .6) / (height * .62));
	for (int i = 0; i < count; i++) {
		const double step = (width - .6) / count, x = -width / 2 + .3 + step * (i + .2);
		if (this->plan.Next() < .14) continue;
		b.Box({x, .18, height * .28}, {x + step * .58, .23, height * b.dice.Between(.62, .76)}, {Paint, look::WHITE}, "b", at, u);
	}
}

/** Lollipop that can turn on its stick. */
void Plant::Sweet(P3 foot, double r, double stick, Tint colour, double period)
{
	b.Cylinder(foot, foot + UP * stick, .12, .12, this->Round(8, 6, 4), {Paint, look::WHITE});
	const P3 c = foot + UP * (stick + r * .9);
	b.Start(Motion::Turn, c, UP, period);
	const int sides = this->Round(18, 10, 6);
	this->Drum(c - AWAY * .22, c + AWAY * .22, r, sides, {Paint, colour});
	if (!b.Far()) for (double q : {.74, .46, .2}) this->Drum(c - AWAY * (.30 - q * .08), c + AWAY * (.30 - q * .08), r * q, sides, {Paint, q == .46 ? colour : look::WHITE});
	b.Stop();
}

/** Key to wind up a toy. */
void Plant::Key(P3 at, P3 out, double size, Tint colour)
{
	const P3 u = Unit(Cross(UP, out)), c = at + out * (size * .55);
	b.Start(Motion::Turn, at, out, 9);
	b.Cylinder(at, c, size * .11, size * .11, this->Round(8, 6, 4), {Paint, colour});
	for (double k : {-1.0, 1.0}) {
		const P3 m = c + u * (k * size * .42) + out * (size * .2);
		const int sides = this->Round(12, 8, 5);
		for (int i = 0; i < sides; i++) {
			auto p = [&](int j) { const double a = 2 * PI * j / sides; return m + u * (size * .36 * std::cos(a)) + out * (size * .36 * std::sin(a)); };
			b.Beam(p(i), p(i + 1), size * .16, size * .16, {Paint, colour});
		}
	}
	b.Stop();
}

/* ---- Things beside buildings. ---- */

/** Pavement around the walls, on which goods can stand. */
void Plant::Yard(bool paved)
{
	if (paved) b.Path(this->place, -hx + .05, hx - .05, -hy + .05, hy - .05);
}

/** Crates, barrels, sacks and flowers along a wall that faces the front. */
void Plant::Goods(double x0, double x1, double y, double z)
{
	if (!b.Near()) return;
	double x = x0;
	while (x < x1 - .8) {
		const P3 at{x + .4, y, z + this->place.Ground(x + .4, y)};
		switch (b.dice.Pick(6)) {
			case 0: { // Crates.
				const double q = b.dice.Between(.28, .38);
				const Tint c = b.Any(look::TIMBERS);
				b.Block(at + P3{-q, -q, -.3}, at + P3{q, q, 2 * q}, {Boards, c}, "d");
				if (b.dice.Next() < .6) b.Block(at + P3{-q * .7, -q * .8, 2 * q}, at + P3{q * .8, q * .6, 3.4 * q}, {Boards, c * 1.15}, "d");
				break;
			}
			case 1: { // Barrels.
				for (double k : {-.25, .32}) {
					const Tint c = k < 0 ? s.accent : TIMBER;
					b.Turned(at + P3{k, k * .4, 0}, {{.22, -.3}, {.29, .38}, {.23, .78}, {0, .78}}, 9, {Paint, c});
					b.Turned(at + P3{k, k * .4, 0}, {{.29, .20}, {.305, .24}, {.29, .28}}, 9, {Paint, look::DARK});
				}
				break;
			}
			case 2: // Sacks.
				for (int i = 0; i < 4; i++) b.Ball(at + P3{(i % 3 - 1) * .34 + (i == 3 ? .16 : 0), b.dice.Between(-.08, .08), i == 3 ? .46 : .16}, {.24, .19, .2}, 7, {Plaster, {.90, .80, .60}});
				break;
			case 3: // Tub with flowers.
				b.Turned(at, {{.30, -.3}, {.36, .42}, {.30, .42}, {0, .36}}, 8, {Boards, TIMBER});
				b.Bush(at + UP * .3, .5);
				break;
			case 4: // Bicycle against the wall.
				for (double k : {-.5, .5}) {
					for (int i = 0; i < 9; i++) {
						auto p = [&](int j) { const double a = 2 * PI * j / 9; return at + P3{k + .32 * std::cos(a), .2, .42 + .32 * std::sin(a)}; };
						b.Beam(p(i), p(i + 1), .05, .05, {Paint, look::DARK});
					}
				}
				for (auto [p, q] : {std::pair{P3{-.5, .2, .42}, P3{-.1, .2, .85}}, {P3{-.1, .2, .85}, P3{.4, .2, .9}}, {P3{.4, .2, 1.02}, P3{.5, .2, .42}}, {P3{-.1, .2, .4}, P3{.4, .2, .85}}, {P3{-.1, .2, .4}, P3{-.18, .2, .98}}}) b.Beam(at + p, at + q, .05, .05, {Paint, s.accent});
				b.Block(at + P3{-.32, .13, .96}, at + P3{-.06, .27, 1.02}, {Paint, look::DARK});
				break;
			default: break; // Room to walk.
		}
		x += b.dice.Between(1.3, 2.6);
	}
}

void Plant::WindPump(P3 foot, double height)
{
	this->Lattice(foot, .6, .2, height, 4, .11, look::WHITE);
	const P3 c = foot + UP * (height + .3) - AWAY * .6;
	b.Beam(c, c + AWAY * 1.2, .1, .1, {Paint, look::DARK});
	b.Block(c + P3{-.03, 1.0, -.45}, c + P3{.03, 1.8, .45}, {Paint, RED});
	b.Start(Motion::Turn, c, AWAY, 4);
	const int blades = this->Round(12, 8, 6);
	for (int i = 0; i < blades; i++) {
		const double a = 2 * PI * i / blades;
		const P3 d{std::cos(a), 0, std::sin(a)}, w = P3{-std::sin(a), .35, std::cos(a)} * (2.7 / blades);
		const P3 p[] = {c + d * .4 - w * .5, c + d * 1.4 - w, c + d * 1.4 + w, c + d * .4 + w * .5}, q[] = {p[3], p[2], p[1], p[0]};
		const Finish f{Paint, i % 3 == 0 ? RED : look::WHITE};
		b.Polygon(p, f);
		b.Polygon(q, f);
	}
	b.Stop();
}

/* ---- Halls. ---- */

/** Windows of one side of a hall, with large doors in the middle. */
Openings Plant::Side(double width, double high, bool doors, int &bays)
{
	bays = std::max(1, static_cast<int>(std::lround(width / (s.toy ? 5.2 : 4.4))));
	const double bay = width / bays;
	const bool brick = s.wall.material == BrickRed || s.wall.material == BrickBuff;
	Opening w;
	w.dark = true;
	w.dress = false;
	w.frame = brick ? look::WHITE : s.accent;
	w.trim = look::STONE;
	w.arch = s.toy ? .5 : brick || s.wall.material == Plaster ? .28 : 0;
	w.columns = 3;
	const double upper = high > 11 ? 2.0 : 0, tall = std::clamp(high - 2.6 - upper * 1.7, 1.2, 7.5), wide = std::min(bay * .55, 2.3);
	w.rows = std::max(2, static_cast<int>(tall / 1.1));
	w.width = wide;
	w.height = tall;
	w.z = 1.3;
	const int middle = bays / 2;
	Openings all;
	for (int i = 0; i < bays; i++) {
		w.x = bay * (i + .5) - wide / 2;
		if (doors && (i == middle || (bays >= 7 && (i == 1 || i == bays - 2)))) {
			Opening d;
			d.door = true;
			d.width = std::min(bay * .74, 3.4);
			d.height = std::min(high - 1.4, i == middle ? 4.3 : 3.5);
			d.x = bay * (i + .5) - d.width / 2;
			d.z = .16;
			d.light = .8;
			d.leaf = s.accent;
			d.frame = look::WHITE;
			d.trim = look::STONE;
			d.dress = false;
			all.push_back(d);
			if (tall > 5.5) {
				Opening u = w;
				u.z = d.Top() + .7;
				u.height = w.Top() - u.z;
				u.rows = 2;
				if (u.height > .8) all.push_back(u);
			}
		} else {
			all.push_back(w);
		}
		if (upper > 0) {
			Opening u = w;
			u.arch = 0;
			u.z = high - upper - .25;
			u.height = upper - .7;
			u.rows = 1;
			all.push_back(u);
		}
	}
	return all;
}

void Plant::Shell(double x0, double x1, double y0, double y1, double high, Top top, bool doors)
{
	int across = 1, along = 1;
	const Openings front = this->Side(x1 - x0, high, doors, across), back = this->Side(x1 - x0, high, false, across), ends = this->Side(y1 - y0, high, doors && y1 - y0 > 9, along);
	b.Body({x0, y0, 0}, {x1, y1, high}, s.wall, front, ends, back, ends);
	b.Foot(this->place, x0, x1, y0, y1);

	const bool boards = s.wall.material == Boards;
	const Finish pier = boards ? Finish{Paint, look::WHITE} : s.wall.material == Plaster || s.toy ? Finish{Plaster, look::WHITE} : Finish{s.wall.material, s.wall.tint * .92};
	const double out = boards ? .07 : .2, half = boards ? .1 : .32;
	if (!b.Far()) {
		for (int i = 0; i <= across; i++) {
			const double x = std::clamp(x0 + (x1 - x0) * i / across, x0 + half - .02, x1 - half + .02);
			b.Block({x - half, y0 - out, .3}, {x + half, y0, high - .1}, pier, "bd");
			b.Block({x - half, y1, .3}, {x + half, y1 + out, high - .1}, pier, "fd");
		}
		for (int i = 0; i <= along; i++) {
			const double y = std::clamp(y0 + (y1 - y0) * i / along, y0 + half - .02, y1 - half + .02);
			b.Block({x0 - out, y - half, .3}, {x0, y + half, high - .1}, pier, "rd");
			b.Block({x1, y - half, .3}, {x1 + out, y + half, high - .1}, pier, "ld");
		}
		const Finish band{Plaster, boards ? look::WHITE : look::STONE};
		b.Block({x0 - out - .1, y0 - out - .1, high - .32}, {x1 + out + .1, y1 + out + .1, high + .02}, band);
	}
	/* Doors get a small roof and a lamp. */
	const double bay = (x1 - x0) / across, door = x0 + bay * (across / 2 + .5);
	if (doors) {
		b.Lamp({door - bay * .47, y0 - out, 3.2}, -AWAY);
		b.Lamp({door + bay * .47, y0 - out, 3.2}, -AWAY);
		if (!b.Far()) {
			const double z = std::min(high - 1.4, 4.3) + .35;
			const P3 p[] = {{door - bay * .46, y0 - 1.05, z}, {door + bay * .46, y0 - 1.05, z}, {door + bay * .46, y0, z + .5}, {door - bay * .46, y0, z + .5}};
			b.Slab(p, .12, s.roof.material, look::WHITE, s.roof.tint);
			if (b.Near()) for (double k : {-.42, .42}) b.Beam({door + bay * k, y0 - .9, z - .08}, {door + bay * k, y0 - .05, z - .8}, .09, .09, {Paint, s.accent});
		}
		this->Goods(x0 + .4, door - 2.4, y0 - .55, .08);
		this->Goods(door + 2.4, x1 - .4, y0 - .55, .08);
	}
	if (b.Near() && !boards && !s.toy && this->Chance(.45)) {
		const double w = std::min(7.0, (x1 - x0) * .3);
		b.Climber(this->place, {x1 - .4, y1 + out, 0}, -RIGHT, w, high * .7, {});
	}
	this->Roof(x0, x1, y0, y1, high, top);
}

/** Returns the highest point. */
double Plant::Roof(double x0, double x1, double y0, double y1, double high, Top top)
{
	const double width = x1 - x0, depth = y1 - y0, cy = (y0 + y1) / 2;
	double peak = high;
	Opening glass;
	glass.dark = true;
	glass.sill = glass.head = glass.dress = false;
	glass.rows = 1;
	glass.frame = look::WHITE;
	switch (top) {
		case Top::SawTooth: {
			const int teeth = std::max(2, static_cast<int>(std::lround(width / 7)));
			const double step = width / teeth, rise = 2.7;
			for (int i = 0; i < teeth; i++) {
				const double a = x0 + step * i, e = a + step, z = high + rise;
				b.Polygon({{a, y0, high}, {e, y0, high}, {e, y0, z}}, s.wall);
				b.Polygon({{e, y1, high}, {a, y1, high}, {e, y1, z}}, s.wall);
				const P3 slope[] = {{a, y0 - .3, high + .18}, {e + .15, y0 - .3, z + .26}, {e + .15, y1 + .3, z + .26}, {a, y1 + .3, high + .18}};
				b.Slab(slope, .22, s.roof.material, look::WHITE, s.roof.tint);
				const int panes = std::max(2, static_cast<int>(depth / 2.6));
				b.Wall({e, y0, 0}, AWAY, depth, high, z, {Paint, s.accent}, Row(b.Far() ? 1 : panes, depth, high + .45, b.Far() ? depth - .8 : depth / panes - .25, rise - .85, glass));
			}
			peak = high + rise;
			break;
		}
		case Top::Lantern: {
			const double pitch = std::atan(std::min(4.0, depth / 2 * .62) / (depth / 2)) * 180 / PI;
			const double t = b.AddGable({x0, x1, y0, y1, high, pitch, s.wall, s.roof, look::WHITE, true, true, true, .45});
			const double a = x0 + width * .16, e = x1 - width * .16, z = t - .5, up = 1.9;
			const int panes = std::max(2, static_cast<int>((e - a) / 2.2));
			glass.columns = 3;
			const Openings row = Row(b.Far() ? 1 : panes, e - a, z + .75, b.Far() ? e - a - .6 : (e - a) / panes - .22, .8, glass);
			b.Body({a, cy - 1.3, z}, {e, cy + 1.3, z + up}, {Paint, look::WHITE}, row, {}, row, {});
			peak = b.AddGable({a, e, cy - 1.3, cy + 1.3, z + up, 26, {Paint, look::WHITE}, s.roof, look::WHITE, true, true, true, .28});
			break;
		}
		case Top::Gables: {
			const int count = std::max(1, static_cast<int>(std::lround(width / 9.5)));
			const double step = width / count;
			for (int i = 0; i < count; i++) {
				const double a = x0 + step * i;
				peak = b.AddGable({a, a + step, y0, y1, high, 36, s.wall, s.roof, look::WHITE, false, true, true, .16});
				if (!b.Far()) b.Attic({a, y0, 0}, RIGHT, step / 2, high + (peak - high) * .28, 1.2, 1.2, look::WHITE, true);
			}
			break;
		}
		case Top::Barrel: {
			const int n = this->Round(10, 6, 3);
			const double rise = std::min(4.4, depth * .3);
			auto arc = [&](int i, double q) { const double a = PI * i / n; return P3{0, cy - (depth / 2 + q) * std::cos(a), high + (rise + q) * std::sin(a)}; };
			std::vector<P3> right, left;
			for (int i = 0; i <= n; i++) right.push_back(arc(i, 0) + RIGHT * x1), left.push_back(arc(n - i, 0) + RIGHT * x0);
			b.Polygon(right, s.wall);
			b.Polygon(left, s.wall);
			const int bands = b.Far() || !s.toy ? 1 : std::max(3, static_cast<int>(width / 3) | 1);
			for (int k = 0; k < bands; k++) {
				const double a = x0 - .35 + (width + .7) * k / bands, e = x0 - .35 + (width + .7) * (k + 1) / bands;
				for (int i = 0; i < n; i++) b.Polygon({arc(i, .25) + RIGHT * a, arc(i, .25) + RIGHT * e, arc(i + 1, .25) + RIGHT * e, arc(i + 1, .25) + RIGHT * a}, {s.roof.material, k % 2 == 1 ? s.accent : s.roof.tint});
			}
			if (!b.Far()) for (double x : {x0 - .35, x1 + .05}) for (int i = 0; i < n; i++) b.Beam(arc(i, .1) + RIGHT * (x + .15), arc(i + 1, .1) + RIGHT * (x + .15), .3, .36, {Paint, look::WHITE});
			if (!b.Far()) for (double k : {-1.0, 1.0}) b.Attic({k < 0 ? x0 : x1, k < 0 ? y1 : y0, 0}, k < 0 ? -AWAY : AWAY, depth / 2, high + rise * .2, 1.7, 1.7, look::WHITE, true);
			peak = high + rise;
			break;
		}
		case Top::Flat: {
			b.Block({x0, y0, high - .2}, {x1, y1, high + .05}, {Concrete, {.90, .86, .80}}, "d");
			const Finish f{Plaster, look::STONE};
			b.Block({x0 - .3, y0 - .3, high}, {x1 + .3, y0 + .25, high + .8}, f);
			b.Block({x0 - .3, y1 - .25, high}, {x1 + .3, y1 + .3, high + .8}, f);
			b.Block({x0 - .3, y0 + .25, high}, {x0 + .25, y1 - .25, high + .8}, f, "fb");
			b.Block({x1 - .25, y0 + .25, high}, {x1 + .3, y1 - .25, high + .8}, f, "fb");
			for (int i = 0; !b.Far() && i < static_cast<int>(width / 6); i++) { // Skylights.
				const double x = x0 + width * (i + .5) / static_cast<int>(width / 6);
				b.Block({x - 1.1, cy - 1.6, high}, {x + 1.1, cy + 1.6, high + .5}, {Paint, look::WHITE}, "d");
				b.Pane({x - 1, cy - 1.5, high + .52}, {x + 1, cy - 1.5, high + .52}, {x + 1, cy + 1.5, high + .52}, {x - 1, cy + 1.5, high + .52}, true);
			}
			peak = high + .8;
			break;
		}
	}
	/* Cowls that turn in the wind. */
	if (top == Top::Lantern || top == Top::Barrel) {
		for (double k : {.3, .7}) {
			const P3 c{x0 + width * k, cy, peak + (top == Top::Lantern ? .1 : .15)};
			b.Cylinder(c, c + UP * .55, .32, .32, this->Round(8, 6, 4), {Paint, STEEL}, false);
			b.Start(Motion::Turn, c + UP * .55, UP, 3);
			b.Turned(c + UP * .55, {{.32, 0}, {.55, .25}, {.5, .6}, {0, .85}}, this->Round(8, 6, 4), {Paint, STEEL});
			if (b.Near()) for (int i = 0; i < 8; i++) { const double a = PI * i / 4; b.Beam(c + P3{.5 * std::cos(a), .5 * std::sin(a), .72}, c + P3{.52 * std::cos(a), .52 * std::sin(a), 1.2}, .05, .12, {Paint, look::DARK}); }
			b.Stop();
		}
	}
	return peak;
}

/** Mines: a low hall, a tower, and a covered belt that climbs to it. */
void Plant::Breaker()
{
	const double x0 = -hx + 1, x1 = hx - 1, y0 = -hy + 1.1, y1 = hy - 1.1, split = x1 - (x1 - x0) * .36, low = h * .55;
	this->Shell(x0, split, y0, y1, low, s.top == Top::Flat ? Top::Flat : Top::Lantern, true);
	/* The tower. */
	int across = 1;
	auto side = [&](double width) {
		Opening w;
		w.dark = true;
		w.dress = false;
		w.frame = look::WHITE;
		w.arch = s.toy ? .5 : 0;
		across = std::max(1, static_cast<int>(width / 3.4));
		Openings all;
		const int floors = std::max(2, static_cast<int>(h / 4.2));
		for (int k = 0; k < floors; k++) all = all + Row(across, width, 1.3 + (h - 1) / floors * k, 1.5, 1.8, w);
		return all;
	};
	b.Body({split, y0 + .6, 0}, {x1, y1 - .6, h}, s.wall, side(x1 - split), side(y1 - y0 - 1.2), side(x1 - split), side(y1 - y0 - 1.2));
	b.Foot(this->place, split, x1, y0 + .6, y1 - .6);
	if (!b.Far()) for (double z : {h * .5, h - .3}) b.Block({split - .15, y0 + .45, z}, {x1 + .15, y1 - .45, z + .3}, {Plaster, look::STONE});
	const double t = b.AddGable({split, x1, y0 + .6, y1 - .6, h, 33, s.wall, s.roof, look::WHITE, false, true, true, .35});
	b.Attic({split, y0 + .6, 0}, RIGHT, (x1 - split) / 2, h + (t - h) * .25, 1.4, 1.4, look::WHITE, true);
	/* The covered belt runs over the roof of the hall and rests on frames. */
	const double y = y1 - 1.3;
	const P3 from{x0 - .3, y, low + 1.2}, to{split + .2, y, h - 1.4}, way = to - from;
	b.Beam(from, to, 2.2, 1.9, {s.wall.material == Boards ? Boards : Paint, s.accent});
	const P3 up = UP * 1.02;
	for (double k : {-1.0, 1.0}) {
		const P3 q = AWAY * (k * 1.35);
		const P3 left[] = {from + q + up - UP * .05, to + q + up - UP * .05, to + up + UP * .55, from + up + UP * .55}, right[] = {left[3], left[2], left[1], left[0]};
		if (k < 0) b.Slab(left, .12, s.roof.material, look::WHITE, s.roof.tint); else b.Slab(right, .12, s.roof.material, look::WHITE, s.roof.tint);
	}
	if (!b.Far()) {
		const int panes = static_cast<int>(Length(way) / 2.2);
		for (int i = 0; i < panes; i++) {
			const P3 p = from + way * ((i + .3) / panes), q = from + way * ((i + .7) / panes), o = -AWAY * 1.12;
			b.Pane(p + o - UP * .35, q + o - UP * .35, q + o + UP * .45, p + o + UP * .45, true);
			b.Pane(q - o - UP * .35, p - o - UP * .35, p - o + UP * .45, q - o + UP * .45, true);
		}
	}
	/* At its foot a hopper, with the wheel that drives the belt. */
	const P3 foot{x0 - .3, y, 0};
	for (double k : {-.8, .8}) b.Beam(this->Ground(foot.x, y + k) - UP * .4, foot + P3{0, k, low + .3}, .25, .25, {Paint, IRON});
	const P3 wheel{x0 - .3, y - 1.35, low + 1.2};
	b.Start(Motion::Turn, wheel, AWAY, 3);
	this->Wheel(wheel, AWAY, .95, 6, s.accent * .8, .16);
	b.Stop();
	if (s.toy) this->Sweet({(split + x1) / 2, 0, t}, 1.5, 1.2, TOYS[this->plan.Pick(6)], 8);
}

void Plant::Hall()
{
	using enum IndustryKind;
	switch (this->kind) {
		case CoalMine: case IronOreMine: case GoldMine: case CopperMine: case DiamondMine: case ToffeeQuarry: case SugarMine:
			this->Yard(true);
			this->Breaker();
			return;
		default: break;
	}
	this->Yard(true);
	const double x0 = -hx + 1.1, x1 = hx - 1.1, y0 = -hy + 1.2, y1 = hy - 1.2;
	/* The second hall of a factory has another roof. */
	const bool second = this->Is("second") || this->Is("press") || this->Is("paint");
	const Top top = second ? (s.top == Top::SawTooth ? Top::Lantern : Top::SawTooth) : s.top;
	const double high = top == Top::SawTooth || top == Top::Gables ? h - .6 : h;
	this->Shell(x0, x1, y0, y1, high, top, true);
	const double width = x1 - x0, cx = 0;
	const P3 front{0, y0 - .22, 0};
	auto sign = [&](double w, double z, Tint c) { this->Sign(front + UP * z, RIGHT, w, 1.1, c); };

	switch (this->kind) {
		case PowerStation: // Transformers at the end, and pipes over the wall.
			for (int i = 0; !b.Far() && i < 4; i++) {
				const double x = x0 + width * (i + .5) / 4;
				b.Cylinder({x, y1 + .5, -.5}, {x, y1 + .5, high * .8}, .32, .32, this->Round(8, 6, 4), {Paint, STEEL});
				b.Beam({x, y1 + .5, high * .78}, {x, y1 - .3, high * .78}, .5, .5, {Paint, STEEL});
			}
			for (int i = 0; i < 4; i++) b.Mark(Anchor::Kind::Lamp, {x0 + width * (i + .5) / 4, y0 - .4, high * .6});
			break;
		case Sawmill: case LumberMill: { // The saw stands outside under a roof, with a log on its bench.
			const double x = x0 + width * .2, y = y0 - .35;
			b.Block({x - 3, y - .5, .75}, {x + 3, y + .2, .95}, {Boards, TIMBER});
			for (double k : {-2.6, 2.6}) b.Beam({x + k, y - .15, -.5}, {x + k, y - .15, .8}, .25, .25, {Paint, look::TIMBERS[1]});
			this->Drum({x - 2.6, y - .15, 1.25}, {x - .1, y - .15, 1.25}, .3, this->Round(9, 6, 4), {Bark, {}});
			const P3 c{x + .4, y - .15, 1.1};
			b.Start(Motion::Turn, c, AWAY, .8);
			this->Drum(c - AWAY * .04, c + AWAY * .04, .8, this->Round(16, 10, 6), {Paint, STEEL});
			if (b.Near()) for (int i = 0; i < 16; i++) { const double a = PI * i / 8; b.Beam(c + P3{.78 * std::cos(a), 0, .78 * std::sin(a)}, c + P3{.92 * std::cos(a + .1), 0, .92 * std::sin(a + .1)}, .07, .13, {Paint, STEEL}); }
			b.Stop();
			break;
		}
		case FoodPlant: case TropicFoodPlant: { // A large fruit above the door.
			sign(6, high - 1.9, s.accent);
			const P3 c{cx, y0 - .5, high + 1.7};
			b.Ball(c, {1.15, .7, 1.1}, this->Round(14, 8, 6), {Paint, this->kind == FoodPlant ? RED : Tint{.98, .66, .22}});
			b.Beam(c + UP * .95, c + P3{.18, 0, 1.55}, .13, .13, {Paint, look::TIMBERS[1]});
			for (double k : {-1.0, 1.0}) if (!b.Far()) b.Ball(c + P3{.35 * k + .1, 0, 1.4}, {.4, .1, .17}, 6, {Paint, look::PAINTS[3]});
			break;
		}
		case PrintingWorks: case PaperMill:
			sign(this->kind == PrintingWorks ? 9 : 6, high - 1.7, s.accent);
			for (int i = 0; b.Near() && i < 5; i++) { // Rolls of paper.
				const double x = x1 - 1 - (i < 3 ? i * .95 : (i - 3) * .95 + .47);
				this->Drum({x, y1 + .25, i < 3 ? .5 : 1.3}, {x, y1 + 1.05, i < 3 ? .5 : 1.3}, .44, 12, {Plaster, look::WHITE});
				this->Drum({x, y1 + .23, i < 3 ? .5 : 1.3}, {x, y1 + 1.07, i < 3 ? .5 : 1.3}, .12, 6, {Paint, TIMBER});
			}
			break;
		case WaterSupply: { // Pipe with a wheel to turn.
			for (double k : {-1.0, 1.0}) {
				const P3 p{k * width * .3, y1 + .55, 0};
				b.Cylinder(p - UP * .5, p + UP * 2.4, .38, .38, this->Round(10, 6, 4), {Paint, s.accent});
				b.Beam(p + UP * 2.1, p + P3{0, -.8, 2.1}, .7, .7, {Paint, s.accent});
				b.Start(Motion::Turn, p + UP * 2.75, UP, 6);
				this->Wheel(p + UP * 2.75, UP, .55, 4, RED, .1);
				b.Stop();
			}
			break;
		}
		case SweetFactory:
			sign(7, high - 1.8, s.accent);
			for (int i = 0; i < 3; i++) this->Sweet({x0 + width * (i + .5) / 3, y0 + .5, high}, 1.5 - .25 * (i % 2), 1.6, TOYS[i * 2], 7 + i);
			break;
		case ToyFactory:
			if (second) {
				for (int i = 0; i < 4; i++) { // Pots of paint.
					const P3 p{x0 + width * (i + .5) / 4, 0, high + 3.7};
					b.Turned(p, {{.8, -.6}, {.8, .9}, {.7, .9}, {.7, .75}, {0, .75}}, this->Round(12, 8, 5), {Paint, TOYS[i]});
				}
			} else {
				sign(8, high - 1.6, s.accent);
				this->Key({x1 + .1, 0, high * .55}, RIGHT, 1.7, GOLD);
			}
			break;
		case FizzyDrinkFactory: { // A bottle on the roof.
			sign(7, high - 1.8, s.accent);
			const P3 p{-width * .28, 0, high + 3.4};
			b.Turned(p, {{1.0, 0}, {1.05, 2.4}, {.38, 3.6}, {.34, 4.5}, {0, 4.5}}, this->Round(14, 8, 6), {Paint, TOYS[3]});
			b.Turned(p, {{1.09, .8}, {1.1, 1.9}}, this->Round(14, 8, 6), {Paint, look::WHITE});
			b.Turned(p, {{.45, 4.3}, {.45, 4.75}, {0, 4.75}}, this->Round(10, 6, 4), {Paint, TOYS[0]});
			break;
		}
		case BubbleGenerator: { // The fan that blows.
			const P3 c{x1 + .12, 0, high * .55};
			b.Cylinder(c - RIGHT * .3, c + RIGHT * .45, 2.3, 2.3, this->Round(18, 10, 6), {Paint, look::WHITE}, false);
			this->Drum(c - RIGHT * .1, c + RIGHT * .05, 2.2, this->Round(18, 10, 6), {Paint, look::DARK});
			b.Start(Motion::Turn, c + RIGHT * .25, RIGHT, 1.5);
			for (int i = 0; i < 5; i++) { const double a = 2 * PI * i / 5; b.Beam(c + RIGHT * .25, c + P3{.25, 1.9 * std::cos(a), 1.9 * std::sin(a)}, .12, .75, {Paint, TOYS[i]}); }
			b.Stop();
			break;
		}
		default:
			if (!second && width > 24) sign(8, high - 1.6, s.accent);
			break;
	}
}

void Plant::Shed()
{
	const bool office = this->Is("office");
	this->Yard(this->kind != IndustryKind::Forest && this->kind != IndustryKind::CandyflossForest);
	const double x0 = -hx + .8, x1 = hx - .8, y0 = -hy + .9, y1 = hy - .9;
	if (office) {
		this->Shell(x0, x1, y0, y1, h, Top::Lantern, true);
		return;
	}
	const bool small = hx < 5;
	Opening door;
	door.door = true;
	door.dress = false;
	door.leaf = s.accent;
	door.light = 0;
	Opening w;
	w.dress = false;
	w.frame = look::WHITE;
	const double width = x1 - x0, depth = y1 - y0, high = std::min(2.9, h - 1.1);
	Openings front = Row(1, width, .16, small ? 1.3 : 3.0, high, door);
	const bool wide = width > 19;
	const int beside = std::max(1, static_cast<int>(width * .34 / 2.8));
	if (wide) { // Three doors, with windows between them.
		front = front + Row(1, width * .3, .16, 2.4, high, door) + Row(1, width * .3, .16, 2.4, high, door, width * .7);
		for (double at : {.03, .245, .625, .84}) front = front + Row(1, width * .13, 1.2, 1.2, 1.3, w, width * at);
	} else if (width > 9) {
		front = front + Row(beside, width * .34, 1.2, 1.2, 1.3, w) + Row(beside, width * .34, 1.2, 1.2, 1.3, w, width * .66);
	}
	const Openings side = Row(std::max(1, static_cast<int>(depth / 3.6)), depth, 1.2, 1.1, 1.2, w), back = Row(std::max(1, static_cast<int>(width / 4)), width, 1.2, 1.1, 1.2, w);
	b.Body({x0, y0, 0}, {x1, y1, h - .8}, s.wall, front, side, back, side);
	b.Foot(this->place, x0, x1, y0, y1);
	const double t = b.AddGable({x0, x1, y0, y1, h - .8, 38 - std::min(12.0, depth * .8), s.wall, s.roof, look::WHITE, true});
	if (!b.Far() && s.wall.material == Boards) {
		for (double x : {x0, x1}) for (double y : {y0, y1}) b.Block({x - .1, y - .1, .2}, {x + .1, y + .1, h - .75}, {Paint, look::WHITE}, "td");
	}
	b.Lamp({(x0 + x1) / 2, y0, high + .35}, -AWAY);
	this->Goods(x0 + .2, -(small ? 1.0 : 1.9), y0 - .45, .05);
	this->Goods(small ? 1.0 : 1.9, x1 - .2, y0 - .45, .05);
	if (wide) { // Small houses on the ridge let warm air out, and a roof covers the ramp.
		for (double k : {.25, .5, .75}) {
			const P3 c{x0 + width * k, (y0 + y1) / 2, t};
			b.Block(c + P3{-1.0, -.7, -.5}, c + P3{1.0, .7, 1.0}, {Paint, look::WHITE}, "d");
			if (b.Near()) for (double q : {-1.0, 1.0}) for (int i = 0; i < 3; i++) b.Block(c + P3{-.8, q < 0 ? -.75 : .7, .3 + i * .2}, c + P3{.8, q < 0 ? -.7 : .75, .4 + i * .2}, {Paint, s.accent});
			b.AddGable({c.x - 1, c.x + 1, c.y - .7, c.y + .7, t + 1.0, 35, {Paint, look::WHITE}, s.roof, look::WHITE, true, true, true, .22});
		}
		const P3 roof[] = {{x0 + width * .32, y0 - .85, 3.35}, {x0 + width * .68, y0 - .85, 3.35}, {x0 + width * .68, y0, 3.75}, {x0 + width * .32, y0, 3.75}};
		b.Slab(roof, .12, s.roof.material, look::WHITE, s.roof.tint);
		for (double k : {.33, .67}) b.Beam({x0 + width * k, y0 - .75, -.4}, {x0 + width * k, y0 - .75, 3.3}, .14, .14, {Paint, look::WHITE});
	} else if (!small && !s.toy) {
		b.Chimney(x0 + width * .2, (y0 + y1) / 2, h - .5, t + 1.1, s.wall.material == Boards ? BrickRed : s.wall.material, .7, .7, 1);
		b.Mark(Anchor::Kind::Smoke, {x0 + width * .2, (y0 + y1) / 2, t + 1.8});
	}
	if (this->Is("spinning")) { // The drum that makes candyfloss.
		const P3 c{x1 - 2.2, 0, t + .1};
		b.Turned(c, {{.5, -1.4}, {.5, .1}, {1.6, .2}, {1.7, 1.0}, {1.5, 1.0}, {1.5, .4}}, this->Round(14, 8, 6), {Paint, look::WHITE});
		b.Start(Motion::Turn, c + UP * .6, UP, 4);
		for (int i = 0; i < 5; i++) { const double a = 2 * PI * i / 5; b.Ball(c + P3{.7 * std::cos(a), .7 * std::sin(a), 1.0 + .25 * (i % 2)}, {.75, .75, .7}, this->Round(9, 6, 4), {Plaster, {.99, .72 - .05 * (i % 2), .82}}); }
		b.Stop();
	} else if (this->Is("winding")) { // The drum of the cable shows at the end.
		const P3 c{x1 + .15, 0, 2.1};
		b.Start(Motion::Turn, c, RIGHT, 4);
		this->Wheel(c, RIGHT, 1.5, 6, s.accent, .2);
		b.Stop();
	}
}

void Plant::Barn()
{
	/* A roof with two slopes on each side. */
	const double x0 = -hx + .9, x1 = hx - .9, y0 = -hy + .9, y1 = hy - .9, low = h * .72, half = (y1 - y0) / 2, knee = low + half * .75, top = knee + half * .32, in = half * .52;
	Opening door;
	door.door = true;
	door.width = 3.2;
	door.height = std::min(3.3, low - .5);
	door.z = .16;
	door.leaf = s.accent;
	door.frame = s.accent;
	door.light = 0;
	door.dress = false;
	Opening w;
	w.dress = false;
	w.frame = look::WHITE;
	const double width = x1 - x0;
	Openings front = Row(1, width, .16, 3.2, door.height, door) + Row(2, width * .36, 1.3, 1.0, 1.1, w) + Row(2, width * .36, 1.3, 1.0, 1.1, w, width * .64);
	const Openings end = Row(1, 2 * half, .16, 2.6, 3.0, door), back = Row(5, width, 1.3, 1.0, 1.1, w);
	b.Body({x0, y0, 0}, {x1, y1, low}, s.wall, front, end, back, end);
	b.Foot(this->place, x0, x1, y0, y1);
	const P3 line[] = {{0, y0 - .45, low - .5}, {0, -in, knee}, {0, 0, top}, {0, in, knee}, {0, y1 + .45, low - .5}};
	for (int i = 0; i < 4; i++) {
		const P3 slope[] = {line[i] + P3{x0 - .5, 0, .25}, line[i] + P3{x1 + .5, 0, .25}, line[i + 1] + P3{x1 + .5, 0, .25}, line[i + 1] + P3{x0 - .5, 0, .25}};
		b.Slab(slope, .2, s.roof.material, look::WHITE, s.roof.tint);
	}
	b.Ridge({x0 - .5, 0, top + .27}, {x1 + .5, 0, top + .27}, s.roof);
	b.Polygon({{x1, y0, low}, {x1, y1, low}, {x1, in, knee}, {x1, 0, top}, {x1, -in, knee}}, s.wall);
	b.Polygon({{x0, y1, low}, {x0, y0, low}, {x0, -in, knee}, {x0, 0, top}, {x0, in, knee}}, s.wall);
	for (double k : {-1.0, 1.0}) {
		const P3 o{k < 0 ? x0 : x1, k < 0 ? y1 : y0, 0}, u = k < 0 ? -AWAY : AWAY;
		if (b.Far()) continue;
		b.Box({half - .9, 0, low + .5}, {half + .9, .1, low + 2.2}, {Paint, look::WHITE}, "b", o, u); // Hatch for hay.
		b.Box({half - .7, .1, low + .7}, {half + .7, .13, low + 2.0}, {Boards, s.wall.tint * .8}, "b", o, u);
		b.Beam({o.x - k * .2, 0, top - .5}, {o.x + k * .85, 0, top - .5}, .18, .2, {Paint, look::TIMBERS[1]});
		if (!b.Near()) continue;
		for (double q : {0.0, 2 * half}) b.Box({q - .1, -.02, .3}, {q + .1, .08, low}, {Paint, look::WHITE}, "bd", o, u);
	}
	if (b.Near()) { // Crosses on the doors, as barns have.
		for (double c : {-.8, .8}) for (double q : {-1.0, 1.0}) b.Beam({c - q * .7, y0 - .06, .35}, {c + q * .7, y0 - .06, door.height - .2}, .06, .13, {Paint, s.accent.r > .9 ? s.wall.tint : look::WHITE});
		for (int i = 0; i < 3; i++) { // Bales.
			const double x = x0 + 1.1 + i * 1.25;
			this->Drum({x - .5, y0 - .55, this->place.Ground(x, y0 - .5) + .42}, {x + .5, y0 - .55, this->place.Ground(x, y0 - .5) + .42}, .45, 10, {Plaster, s.toy ? TOYS[i] : Tint{.95, .80, .42}});
		}
		for (int i = 0; i < 4; i++) { // Milk cans.
			const P3 p = this->Ground(2.6 + i * .55, y0 - .5);
			b.Turned(p, {{.2, -.2}, {.2, .5}, {.1, .66}, {.15, .82}, {0, .84}}, 8, {Paint, STEEL});
		}
	}
	b.Lamp({2.1, y0, 2.6}, -AWAY);
	/* Small tower for air, with a weathercock. */
	const P3 c{x0 + width * .5, 0, top};
	b.Block(c + P3{-.7, -.7, -.3}, c + P3{.7, .7, 1.4}, {Paint, look::WHITE}, "d");
	b.Spire(c.x, c.y, 1.0, c.z + 1.4, c.z + 2.4, s.roof);
	b.Start(Motion::Swing, c + UP * 3.0, UP, 11, .7);
	b.Beam(c + P3{0, 0, 2.3}, c + P3{0, 0, 3.2}, .06, .06, {Paint, look::DARK});
	b.Beam(c + P3{-.6, 0, 3.0}, c + P3{.6, 0, 3.0}, .06, .12, {Paint, GOLD});
	b.Block(c + P3{.2, -.03, 3.0}, c + P3{.7, .03, 3.4}, {Paint, GOLD});
	b.Stop();
	if (this->kind == IndustryKind::Farm || this->kind == IndustryKind::TropicFarm || this->kind == IndustryKind::End) this->WindPump(this->Ground(hx - .2, hy - .1), 7.5);
	if (this->kind == IndustryKind::BatteryFarm) for (int i = 0; i < 3; i++) { // Batteries grow behind the barn.
		const P3 p = this->Ground(x0 + 2 + i * 1.6, y1 + .5);
		b.Turned(p, {{.32, -.4}, {.32, 1.2}, {0, 1.2}}, this->Round(9, 6, 4), {Paint, TOYS[1]});
		b.Turned(p + UP * 1.2, {{.32, 0}, {.32, .4}, {.12, .4}, {.12, .55}, {0, .55}}, this->Round(9, 6, 4), {Paint, GOLD});
	}
}

void Plant::Warehouse()
{
	if (this->kind == IndustryKind::ToyShop) return this->ToyShop();
	this->Yard(true);
	/* The loading platform is along the front. */
	const double x0 = -hx + .8, x1 = hx - .8, y0 = -hy + 1.7, y1 = hy - .8, width = x1 - x0, depth = y1 - y0, high = h - 1.6;
	const int bays = std::max(2, static_cast<int>(width / 5));
	Opening door;
	door.door = true;
	door.light = 0;
	door.leaf = s.accent;
	door.dress = false;
	Opening w;
	w.dress = false;
	w.arch = s.wall.material == Boards ? 0 : .28;
	w.frame = look::WHITE;
	w.columns = 3;
	const Openings front = Row(bays, width, 1.1, 2.5, 2.8, door) + (high > 5.6 ? Row(bays, width, 4.6, 1.6, 1.2, w) : Openings{}), side = Row(std::max(2, static_cast<int>(depth / 4)), depth, 1.6, 1.4, 2.0, w), back = Row(bays, width, 1.6, 1.4, 2.0, w);
	b.Body({x0, y0, 0}, {x1, y1, high}, s.wall, front, side, back, side);
	b.Foot(this->place, x0, x1, y0, y1);
	const bool long_side = width > depth;
	const double half = (long_side ? depth : width) / 2, pitch = std::min(35.0, std::atan(4.6 / half) * 180 / PI);
	b.AddGable({x0, x1, y0, y1, high, pitch, s.wall, s.roof, look::WHITE, long_side, true, true, .45});
	b.Block({x0, y0 - 1.3, -1.2}, {x1, y0, 1.0}, {Concrete, {.95, .90, .82}}, "bd");
	const P3 roof[] = {{x0, y0 - 1.55, 4.1}, {x1, y0 - 1.55, 4.1}, {x1, y0, 4.5}, {x0, y0, 4.5}};
	b.Slab(roof, .12, s.roof.material, look::WHITE, s.roof.tint);
	for (int i = 0; i <= bays; i++) {
		const double x = std::clamp(x0 + width * i / bays, x0 + .15, x1 - .15);
		if (!b.Far()) b.Beam({x, y0 - 1.15, 1}, {x, y0 - 1.15, 4.0}, .14, .14, {Paint, s.accent});
		if (i < bays) b.Mark(Anchor::Kind::Lamp, {x + width / bays / 2, y0 - .3, 3.9});
	}
	for (int i = 0; b.Near() && i < bays * 2; i++) { // Goods wait on the platform.
		const double x = x0 + width * (i / 2 + (i % 2 == 0 ? .08 : .92)) / bays, q = b.dice.Between(.25, .42);
		if (x < x0 + .5 || x > x1 - .5) continue;
		b.Block({x - q, y0 - .15 - 2 * q, 1.0}, {x + q, y0 - .15, 1.0 + 2 * q}, {Boards, s.toy ? TOYS[i % 6] : b.Any(look::TIMBERS)}, "d");
	}
	if (hx > 10) this->Sign({0, y0, high - 1.1}, RIGHT, 5, .8, s.accent);
}

void Plant::ToyShop()
{
	this->Yard(true);
	const double x0 = -hx + 1.2, x1 = hx - 1.2, y0 = -hy + 1.6, y1 = hy - 1, width = x1 - x0, high = h - 3.4;
	Opening door;
	door.door = true;
	door.leaf = TOYS[0];
	Opening shop;
	shop.sill = shop.head = shop.dress = false;
	shop.dark = true;
	shop.columns = 4;
	shop.rows = 1;
	shop.frame = TOYS[2];
	Opening round;
	round.arch = .5;
	const Openings front = Row(1, width, .16, 1.8, 2.7, door) + Row(1, width * .38, .6, 5, 2.4, shop) + Row(1, width * .38, .6, 5, 2.4, shop, width * .62) + Row(5, width, 4.5, 1.4, 1.9, round), side = Row(3, y1 - y0, 1.2, 1.4, 1.7, round) + Row(3, y1 - y0, 4.5, 1.4, 1.9, round);
	b.flowers = .5;
	b.Body({x0, y0, 0}, {x1, y1, high}, s.wall, front, side, side, side);
	b.Foot(this->place, x0, x1, y0, y1);
	b.AddGable({x0, x1, y0, y1, high, 38, s.wall, s.roof, look::WHITE, true});
	for (double k : {-1.0, 1.0}) b.Awning({0, y0, 0}, RIGHT, k * width * .31 - 2.6, k * width * .31 + 2.6, 3.0, 3.7, 1.2, k < 0 ? TOYS[0] : TOYS[1]);
	this->Sign({0, y0, 3.35}, RIGHT, 3.2, .8, TOYS[1]);
	b.Lamp({-1.3, y0, 2.3}, -AWAY);
	b.Lamp({1.3, y0, 2.3}, -AWAY);
	/* Round towers of building blocks, with flags. */
	for (double k : {-1.0, 1.0}) {
		const P3 c{k * (width / 2 - .3), y0 + .5, 0};
		for (int i = 0; i < 4; i++) b.Turned(c + UP * ((high + 1) * i / 4), {{1.35, i == 0 ? -1.2 : 0}, {1.35, (high + 1) / 4}, {0, (high + 1) / 4}}, this->Round(12, 8, 5), {Paint, TOYS[(i + (k < 0 ? 0 : 3)) % 6]});
		b.Spire(c.x, c.y, 1.7, high + 1, high + 3.6, {Paint, TOYS[k < 0 ? 1 : 3]}, this->Round(10, 8, 5));
		b.Ball({c.x, c.y, high + 3.7}, {.25, .25, .25}, 6, {Paint, GOLD});
	}
	/* A star that turns above the roof. */
	const P3 c{0, (y0 + y1) / 2, h + 3.2};
	b.Beam({0, c.y, h - .8}, c, .14, .14, {Paint, look::WHITE});
	b.Start(Motion::Turn, c, UP, 6);
	for (int i = 0; i < 5; i++) {
		auto p = [&](int j, double r, double y) { const double a = PI / 2 + PI * j / 5; return c + P3{r * std::cos(a), y, r * std::sin(a)}; };
		for (double y : {-.25, .25}) for (int j : {2 * i - 1, 2 * i}) {
			const P3 e = p(j, j % 2 == 0 ? 1.5 : .65, 0), f = p(j + 1, j % 2 == 0 ? .65 : 1.5, 0), m = c + AWAY * y;
			if (y < 0) b.Polygon({m, e, f}, {Paint, GOLD}); else b.Polygon({m, f, e}, {Paint, GOLD});
		}
	}
	b.Stop();
}

/** Old mill of brick, four floors high. */
void Plant::Mill()
{
	this->Yard(true);
	const double x0 = -hx + 1, x1 = hx - 1, y0 = -hy + 1.2, y1 = hy - 2.6, high = h - .5;
	const int floors = std::max(2, static_cast<int>(high / 3.9));
	Opening w;
	w.arch = .28;
	w.dress = false;
	w.columns = 3;
	w.rows = 3;
	Openings front, side;
	for (int k = 0; k < floors; k++) {
		front = front + Row(b.Far() ? 5 : 9, x1 - x0, 1.2 + k * high / floors, b.Far() ? 2.4 : 1.5, 2.2, w);
		side = side + Row(3, y1 - y0, 1.2 + k * high / floors, 1.4, 2.2, w);
	}
	b.Body({x0, y0, 0}, {x1, y1, high}, s.wall, front, side, front, side);
	b.Foot(this->place, x0, x1, y0, y1);
	if (!b.Far()) for (int k = 1; k <= floors; k++) b.Block({x0 - .12, y0 - .12, high * k / floors - .15}, {x1 + .12, y1 + .12, high * k / floors + .1}, {Plaster, look::STONE});
	const double cy = (y0 + y1) / 2, t = b.AddGable({x0, x1, y0, y1, high, 34, s.wall, {Paint, COPPER}, look::WHITE, true});
	b.Body({-2.2, y0 - .3, high - .5}, {2.2, cy, t + 1.6}, s.wall, Row(1, 4.4, high + .8, 1.6, 2.4, w)); // House of the hoist.
	b.AddGable({-2.2, 2.2, y0 - .3, cy, t + 1.6, 40, s.wall, {Paint, COPPER}, look::WHITE, false});
	b.Beam({0, y0 - 1.6, t + 1.4}, {0, y0, t + 1.4}, .22, .25, {Paint, look::DARK});
	/* The wheel, which water once drove. */
	const P3 c{x0 + 6, y1 + 1.1, 2.6};
	b.Beam(c - AWAY * 1.2, c + AWAY * .9, .3, .3, {Paint, look::DARK});
	b.Start(Motion::Turn, c, AWAY, 9);
	for (double k : {-.7, .7}) this->Wheel(c + AWAY * k, AWAY, 2.9, 8, look::TIMBERS[1], .2);
	const int blades = this->Round(16, 10, 6);
	for (int i = 0; i < blades; i++) { const double a = 2 * PI * i / blades; const P3 d{2.7 * std::cos(a), 0, 2.7 * std::sin(a)}; b.Beam(c + d - AWAY * .7, c + d + AWAY * .7, .1, .55, {Boards, TIMBER}); }
	b.Stop();
	const P3 stack{x1 - 1.6, y1 + 1.2, 0};
	b.Block(stack + P3{-1.3, -1.3, -1.2}, stack + P3{1.3, 1.3, 4}, s.wall);
	b.Turned(stack, {{1.1, 4}, {.75, 27}, {.95, 27.2}, {.95, 28}, {.6, 28}, {.6, 27}}, this->Round(16, 10, 6), s.wall);
	b.Mark(Anchor::Kind::Smoke, stack + UP * 28.2);
	b.Lamp({-1.4, y0, 3}, -AWAY);
	this->Goods(x0 + .5, x1 - .5, y0 - .55, .08);
}

/** Of logs, with a verandah. */
void Plant::Cabin()
{
	const double x0 = -hx + .7, x1 = hx - .7, y0 = -hy + 1.9, y1 = hy - .5, high = 2.7, width = x1 - x0;
	const Finish wall = s.toy ? s.wall : Finish{Boards, look::TIMBERS[2]};
	Opening door;
	door.door = true;
	door.leaf = s.accent;
	Opening w;
	w.frame = look::WHITE;
	b.flowers = .8;
	b.shutters = s.accent;
	b.Body({x0, y0, 0}, {x1, y1, high}, wall, Row(1, width, .16, 1.1, 2.1, door) + Row(1, width * .4, .95, 1.1, 1.1, w) + Row(1, width * .4, .95, 1.1, 1.1, w, width * .6), Row(1, y1 - y0, .95, 1.1, 1.1, w), Row(2, width, .95, 1.0, 1.0, w), Row(1, y1 - y0, .95, 1.1, 1.1, w));
	b.Foot(this->place, x0, x1, y0 - 1.5, y1);
	if (b.Near() && !s.toy) for (double x : {x0, x1}) for (double y : {y0, y1}) for (int k = 0; k < 9; k++) { // Ends of the logs.
		const double z = .3 + k * .29;
		if (k % 2 == 0) this->Drum({x - .28, y, z}, {x + .28, y, z}, .14, 7, {Bark, {}}); else this->Drum({x, y - .28, z}, {x, y + .28, z}, .14, 7, {Bark, {}});
	}
	const double t = b.AddGable({x0, x1, y0, y1, high, 45, wall, s.roof, look::WHITE, true});
	const P3 roof[] = {{x0 - .3, y0 - 1.6, 2.35}, {x1 + .3, y0 - 1.6, 2.35}, {x1 + .3, y0, 2.75}, {x0 - .3, y0, 2.75}};
	b.Slab(roof, .14, s.roof.material, look::WHITE, s.roof.tint);
	for (double x : {x0 + .1, x0 + width * .33, x0 + width * .67, x1 - .1}) b.Beam({x, y0 - 1.4, .3}, {x, y0 - 1.4, 2.35}, .16, .16, {Paint, look::WHITE});
	if (!b.Far()) {
		b.Rail({x0 + .1, y0 - 1.4, .3}, {x0 + width * .33, y0 - 1.4, .3}, .85, look::WHITE);
		b.Rail({x0 + width * .67, y0 - 1.4, .3}, {x1 - .1, y0 - 1.4, .3}, .85, look::WHITE);
	}
	b.Chimney(x0 + 1.3, (y0 + y1) / 2 + .6, high, t + .9, Stone, .85, .85, 1);
	b.Mark(Anchor::Kind::Smoke, {x0 + 1.3, (y0 + y1) / 2 + .6, t + 1.6});
	b.Lamp({.9, y0, 2.0}, -AWAY);
	if (!b.Near()) return;
	for (int i = 0; i < 12; i++) this->Drum({x1 + .12, y0 + .4 + i % 4 * .3, .35 + i / 4 * .26}, {x1 + .52, y0 + .4 + i % 4 * .3, .35 + i / 4 * .26}, .14, 7, {Bark, {}}); // Firewood.
	const P3 block = this->Ground(x0 - .1, y0 - 1.2);
	b.Cylinder(block - UP * .3, block + UP * .5, .26, .26, 9, {Bark, {}});
	b.Beam(block + P3{0, 0, .5}, block + P3{-.1, -.35, 1.15}, .05, .05, {Paint, TIMBER});
}

void Plant::House()
{
	HomeStyle style;
	style.schemes = {{s.wall.material == Boards ? Plaster : s.wall.material, s.wall.material == Boards ? Boards : Plaster}};
	style.roofs = {s.roof};
	style.floors = h > 5 ? 2 : 1;
	style.wings = false;
	if (this->kind == IndustryKind::TropicFarm || this->kind == IndustryKind::FruitPlantation) style.verandah = true;
	AddHome(b, static_cast<uint64_t>(this->plan.Next() * 1e9), this->place, style);
}

void Plant::Bank()
{
	const double x0 = -hx + .7, x1 = hx - .7, y0 = -hy + 2.6, y1 = hy - .5, high = h - 3.4, width = x1 - x0;
	const Finish stone = s.wall;
	const Finish trim{Plaster, look::STONE};
	this->Yard(true);
	Opening w;
	w.dress = false;
	w.arch = .5;
	w.rows = 4;
	w.dark = true;
	w.trim = look::STONE;
	Opening door = w;
	door.door = true;
	door.leaf = {.42, .28, .20};
	const Openings side = Row(4, y1 - y0, 1.8, 1.4, 3.8, w) + Row(4, y1 - y0, high - 2.6, 1.2, 1.3, w);
	b.Body({x0, y0, 0}, {x1, y1, high}, stone, Row(1, width, .96, 2.0, 4.2, door) + Row(4, width, 2.0, 1.2, 3.4, w), side, Row(5, width, 1.8, 1.4, 3.8, w), side);
	b.Foot(this->place, x0, x1, y0 - 1.9, y1);
	for (int i = 0; i < 4; i++) b.Block({x0 - .02, y0 - 2.0 + i * .22, -.8}, {x1 + .02, y0, .3 + i * .22}, trim, "bd");
	const int columns = 6;
	for (int i = 0; i < columns; i++) {
		const P3 c{x0 + .7 + (width - 1.4) * i / (columns - 1), y0 - .75, .96};
		const double up = high - 1.9 - c.z;
		b.Turned(c, {{.52, 0}, {.52, .2}, {.42, .3}, {.36, up - .5}, {.52, up - .2}, {.52, up}}, this->Round(14, 8, 5), trim);
	}
	b.Block({x0 - .1, y0 - 1.4, high - 1.9}, {x1 + .1, y0, high}, trim);
	b.Block({x0 - .35, y0 - 1.65, high}, {x1 + .35, y1 + .35, high + .3}, trim);
	b.AddGable({x0, x1, y0 - 1.4, y1, high + .3, 22, stone, s.roof, look::STONE, false, true, true, .3});
	this->Sign({0, y0 - 1.4, high - 1.4}, RIGHT, 6, .85, {.24, .32, .36});
	/* Clock, or a diamond, in the gable. */
	const P3 c{0, y0 - 1.45, high + 1.35};
	if (this->kind == IndustryKind::DiamondBank) {
		b.Turned(c - UP * .8, {{0, 0}, {.8, .85}, {.5, 1.25}, {0, 1.25}}, 6, {Paint, {.62, .90, .98}}, .3);
	} else {
		this->Drum(c + AWAY * .1, c - AWAY * .1, .85, this->Round(18, 10, 6), {Paint, GOLD});
		this->Drum(c + AWAY * .05, c - AWAY * .14, .7, this->Round(18, 10, 6), {Paint, look::WHITE});
		if (b.Near()) for (P3 q : {P3{0, 0, .5}, P3{.32, 0, .15}}) b.Beam(c - AWAY * .17, c + q - AWAY * .17, .05, .07, {Paint, look::DARK});
	}
	for (double k : {-1.0, 1.0}) {
		b.Lamp({k * 1.5, y0, 3.4}, -AWAY);
		if (!b.Near()) continue;
		const P3 p{k * (width / 2 - .5), y0 - 2.3, this->place.Ground(k * width / 2, y0 - 2.3)};
		b.Turned(p, {{.35, -.3}, {.45, .55}, {.35, .55}, {0, .5}}, 8, trim);
		b.Bush(p + UP * .4, .6);
	}
}

/** Of a company. It grows from a small office to a tower with wings. */
void Plant::Headquarters()
{
	this->Yard(true);
	const Finish wall{this->Chance(.5) ? BrickBuff : BrickRed, {}}, trim{Plaster, look::STONE};
	const Tint frame{.30, .46, .50};
	auto part = [&](double half, double z0, double z1, bool ground) {
		Opening w;
		w.dark = true;
		w.dress = false;
		w.surround = false;
		w.frame = frame;
		w.columns = 3;
		const int floors = std::max(1, static_cast<int>((z1 - z0) / 3.5)), bays = std::max(2, static_cast<int>(2 * half / (b.Far() ? 6 : 3.4)));
		const double step = (z1 - z0) / floors;
		Openings all, front;
		for (int k = 0; k < floors; k++) {
			const Openings row = Row(bays, 2 * half, z0 + k * step + 1.0, 2 * half / bays * .72, step - 1.6, w);
			all = all + row;
			if (k > 0 || !ground) front = front + row; else for (const Opening &o : row) if (std::abs(o.Middle() - half) > 2.4 + o.width / 2) front.push_back(o);
		}
		if (ground) {
			Opening door;
			door.door = true;
			door.leaf = door.frame = frame;
			door.dress = false;
			front = front + Row(1, 2 * half, .16, 2.6, 2.7, door);
		}
		b.Body({-half, -half, z0}, {half, half, z1}, wall, front, all, all, all);
		if (!b.Far()) {
			for (int k = 1; k < floors; k++) b.Block({-half - .08, -half - .08, z0 + k * step - .12}, {half + .08, half + .08, z0 + k * step + .12}, trim);
			for (double x : {-half, half}) for (double y : {-half, half}) b.Block({x - .35, y - .35, z0}, {x + .35, y + .35, z1}, trim, "td");
		}
		b.Block({-half - .4, -half - .4, z1 - .05}, {half + .4, half + .4, z1 + .35}, trim);
		b.Block({-half + .1, -half + .1, z1 + .3}, {half - .1, half - .1, z1 + .42}, {Lawn, {.80, .95, .70}}, "d");
	};
	const double wide = hx - 1.6;
	part(wide, 0, std::min(h, 9.0), true);
	b.Foot(this->place, -wide, wide, -wide, wide);
	double half = wide;
	if (h > 9) part(half = wide * .74, 9.35, std::min(h, 22.0), false);
	if (h > 22) part(half = wide * .5, 22.35, h, false);
	auto trees = [&](double outer, double inner, double z) {
		for (int i = 0; !b.Far() && i < 8; i++) {
			const double a = PI / 4 * i + PI / 8, q = (outer + inner) / 2 / std::max(std::abs(std::cos(a)), std::abs(std::sin(a)));
			if (i % 2 == 0) b.Tree({q * std::cos(a), q * std::sin(a), z}, .3); else b.Bush({q * std::cos(a), q * std::sin(a), z}, .9);
		}
	};
	if (h > 9) trees(wide, wide * .74, 9.4);
	if (h > 22) trees(wide * .74, wide * .5, 22.4);
	/* Copper roof with a flag, and the clock below it. */
	b.Hip(-half * .7, half * .7, -half * .7, half * .7, h + .4, 38, {Paint, COPPER});
	const P3 top{0, 0, h + .4 + half * .7 * .78};
	b.Cylinder(top - UP * .5, top + UP * 5, .1, .05, this->Round(8, 6, 4), {Paint, look::WHITE});
	b.Start(Motion::Swing, top + UP * 4.3, UP, 5, .25);
	b.Block(top + P3{.05, -.03, 3.6}, top + P3{2.4, .03, 4.9}, {Plaster, RED});
	b.Stop();
	b.Mark(Anchor::Kind::Lamp, top + UP * 5.1);
	b.Block({-2.8, -wide - 1.5, 3.3}, {2.8, -wide, 3.55}, trim);
	for (double k : {-1.0, 1.0}) {
		b.Turned({k * 2.4, -wide - 1.2, 0}, {{.2, -.6}, {.2, 3.3}}, this->Round(8, 6, 4), trim);
		b.Lamp({k * 1.9, -wide, 2.3}, -AWAY);
		if (b.Near()) for (double q : {4.2, 7.0}) b.Bush(this->Ground(k * q, -wide - .7), .75);
	}
	this->Sign({0, -wide - 1.5, 3.6}, RIGHT, 5, .9, RED);
}

/* ---- Machines. ---- */

void Plant::Headframe()
{
	this->Yard(true);
	const Tint c = s.toy ? s.accent : this->kind == IndustryKind::GoldMine ? TIMBER : this->kind == IndustryKind::CoalMine ? Tint{.30, .50, .50} : RUST;
	const double half = std::min(hx, hy) - 1.1, z = h - 2.4;
	/* The house over the shaft. */
	Opening w;
	w.dark = true;
	w.dress = false;
	w.arch = s.wall.material == Boards ? 0 : .28;
	Opening door;
	door.door = true;
	door.dress = false;
	door.leaf = s.accent;
	door.light = 0;
	const double in = half - .5;
	b.Body({-in, -in, 0}, {in, in, 4.6}, s.wall, Row(1, 2 * in, .16, 2.4, 2.8, door), Row(2, 2 * in, 1.3, 1.2, 2.0, w), Row(2, 2 * in, 1.3, 1.2, 2.0, w), Row(2, 2 * in, 1.3, 1.2, 2.0, w));
	b.Foot(this->place, -in, in, -in, in);
	b.Hip(-in, in, -in, in, 4.6, 30, s.roof);
	this->Lattice({}, half, 1.5, z, 5, .34, c);
	/* The legs that lean towards the winding house. */
	for (double y : {-1.4, 1.4}) {
		const P3 top{-1.2, y, z - 1}, foot{-hx + .3, y * 1.6, this->place.Ground(-hx + .3, y) - .4};
		b.Beam(foot, top, .42, .42, {Paint, c});
		if (y > 0) continue;
		for (double t : {.25, .5, .75}) b.Beam(foot + (top - foot) * t, foot + (top - foot) * t + AWAY * ((1.6 + (1 - 1.6) * t) * 2.8), .22, .22, {Paint, c});
	}
	b.Block({-2.2, -2.0, z}, {2.2, 2.0, z + .2}, {Boards, TIMBER});
	if (b.Near()) {
		const P3 q[] = {{-2.1, -1.9, z + .2}, {2.1, -1.9, z + .2}, {2.1, 1.9, z + .2}, {-2.1, 1.9, z + .2}};
		for (int i = 0; i < 4; i++) b.Rail(q[i], q[(i + 1) % 4], .95, look::WHITE);
		this->Ladder({half * .3 + 1.2, 0, 5}, RIGHT, z - 5, look::WHITE);
	}
	for (double y : {-.65, .65}) { // The wheels turn towards each other: one cage goes up when the other goes down.
		const P3 o{0, y, z + 2.1};
		for (double x : {-1.0, 1.0}) b.Beam({x * 1.5, y * 1.6, z + .2}, {0, y * 1.6, z + 2.2}, .2, .2, {Paint, c});
		b.Start(Motion::Turn, o, y < 0 ? AWAY : -AWAY, 5);
		this->Wheel(o, AWAY, 1.85, 8, s.toy ? TOYS[y < 0 ? 0 : 2] : look::DARK, .2);
		b.Stop();
		if (!b.Far()) b.Beam({-hx + .1, y, 5.2}, o + P3{-1.1, 0, 1.5}, .05, .05, {Paint, look::DARK});
	}
	b.Mark(Anchor::Kind::Lamp, {0, 0, h + 2});
	b.Lamp({1.7, -in, 3}, -AWAY);
}

void Plant::Heap()
{
	/* Lumps in rings that get smaller. The edge lies on the ground. */
	const int sides = this->Round(26, 16, 9), rings = this->Round(8, 5, 3);
	const Tint c = s.cargo;
	const Material m = Plaster;
	const double lean = this->plan.Between(-.18, .18), wave = this->plan.Between(0, 6);
	const double ax = hx - 1.6, ay = hy - 1.6;
	auto at = [&](int ring, int i) {
		const double t = static_cast<double>(ring) / rings, a = 2 * PI * (i % sides) / sides;
		const double bump = 1 + .10 * std::sin(3 * a + wave) + .06 * std::sin(7 * a + wave * 2 + ring);
		const double r = 1 - t;
		const P3 p{ax * r * bump * std::cos(a) / 1.12 + lean * ax * t, ay * r * bump * std::sin(a) / 1.12, 0};
		return P3{p.x, p.y, ring == 0 ? this->place.Ground(p.x, p.y) - .4 : h * (1 - std::pow(r, 1.15)) * (1 + .05 * std::sin(5 * a + ring * 2.3))};
	};
	const P3 peak{lean * ax, 0, h};
	for (int k = 0; k < rings; k++) for (int i = 0; i < sides; i++) {
		const Finish f{m, c * (.88 + .24 * std::abs(std::sin(i * 12.9 + k * 7.7)))};
		if (k == rings - 1) {
			b.Polygon({at(k, i), at(k, i + 1), peak}, f);
		} else {
			b.Polygon({at(k, i), at(k, i + 1), at(k + 1, i + 1)}, f);
			b.Polygon({at(k, i), at(k + 1, i + 1), at(k + 1, i)}, f);
		}
	}
	for (int i = 0; b.Near() && i < 34; i++) { // Loose lumps at the foot.
		const double a = b.dice.Next() * 2 * PI, q = b.dice.Between(.90, 1.0), r = b.dice.Between(.12, .38);
		const P3 p = this->Ground(ax * q * std::cos(a), ay * q * std::sin(a));
		b.Ball(p + UP * (r * .4), {r, r * b.dice.Between(.7, 1), r * .8}, 5, {m, c * b.dice.Between(.85, 1.2)});
	}
	for (int i = 0; b.Near() && i < 70; i++) { // And on its sides.
		const int k = static_cast<int>(b.dice.Pick(rings - 1)), n = static_cast<int>(b.dice.Pick(sides));
		const double t = b.dice.Next(), r = b.dice.Between(.2, .5);
		const P3 p = at(k, n) * (1 - t) + at(k + 1, n + 1) * t;
		if (p.z > this->place.Ground(p.x, p.y)) b.Ball(p, {r, r * b.dice.Between(.7, 1), r * .8}, 5, {m, c * b.dice.Between(.8, 1.25)});
	}
	/* The belt that made it. */
	const P3 foot = this->Ground(-hx + .5, hy - .8) + UP * .6, end = peak + UP * 2.2, way = end - foot;
	b.Beam(foot, end, 1.0, .3, {Paint, s.accent});
	if (!b.Far()) {
		for (double q : {-.55, .55}) {
			const P3 side = Unit(Cross(way, UP)) * q;
			b.Beam(foot + side + UP * .55, end + side + UP * .55, .09, .09, {Paint, s.accent * .8});
			for (int i = 0; i <= 12; i++) b.Beam(foot + way * (i / 12.0) + side, foot + way * (i / 12.0) + side + UP * .55, .07, .07, {Paint, s.accent * .8});
		}
		b.Beam(foot + way * .04 + UP * .2, end - way * .02 + UP * .2, .7, .08, {Paint, look::DARK});
	}
	const P3 leg = foot + way * .45, stand = this->Ground(leg.x, leg.y) - UP * .5;
	for (double q : {-.7, .7}) b.Beam(stand + P3{q * 1.6, q, 0}, leg + P3{q * .5, q * .4, -.1}, .2, .2, {Paint, IRON});
	b.Start(Motion::Turn, end, Unit(Cross(way, UP)), 2);
	const P3 side = Unit(Cross(way, UP)) * .55;
	this->Drum(end - side, end + side, .32, this->Round(9, 6, 4), {Paint, look::DARK});
	if (b.Near()) for (double q : {0.0, PI / 2}) b.Beam(end - side * 1.12 + UP * (.25 * std::cos(q)) + Unit(way) * (.25 * std::sin(q)), end - side * 1.12 - UP * (.25 * std::cos(q)) - Unit(way) * (.25 * std::sin(q)), .1, .1, {Paint, s.accent});
	b.Stop();
	/* A wagon on short rails. */
	const double y = -hy + .8;
	if (!b.Near()) return;
	for (double q : {-.35, .35}) b.Beam(this->Ground(-3.5, y + q) + UP * .08, this->Ground(3.5, y + q) + UP * .08, .07, .1, {Paint, IRON});
	for (int i = -4; i <= 4; i++) b.Beam(this->Ground(i * .8, y - .6) + UP * .01, this->Ground(i * .8, y + .6) + UP * .01, .2, .1, {Paint, look::TIMBERS[1]});
	const P3 w = this->Ground(this->plan.Between(-2, 2), y) + UP * .13;
	for (double x : {-.45, .45}) for (double q : {-.35, .35}) this->Drum(w + P3{x, q - .04, .2}, w + P3{x, q + .04, .2}, .2, 8, {Paint, look::DARK});
	const P3 l[] = {w + P3{-.6, -.35, .35}, w + P3{.6, -.35, .35}, w + P3{.6, .35, .35}, w + P3{-.6, .35, .35}}, u[] = {w + P3{-.9, -.6, 1.0}, w + P3{.9, -.6, 1.0}, w + P3{.9, .6, 1.0}, w + P3{-.9, .6, 1.0}};
	for (int i = 0; i < 4; i++) b.Polygon({l[i], l[(i + 1) % 4], u[(i + 1) % 4], u[i]}, {Paint, s.accent});
	b.Polygon({u[0], u[1], u[2], u[3]}, {m, c});
	b.Ball(w + UP * 1.0, {.7, .45, .28}, 7, {m, c});
}

void Plant::Chimney()
{
	if (this->Is("flare")) return this->Flare();
	const double r = std::min(hx, hy) * .92, base = std::min(5.0, h * .14);
	const int sides = this->Round(20, 12, 6);
	const Finish wall = s.toy ? Finish{Plaster, look::WHITE} : s.wall.material == BrickBuff || s.wall.material == BrickRed ? s.wall : Finish{BrickRed, {}}, trim{Plaster, look::STONE};
	/* An eight-sided foot, then the shaft. */
	b.Turned({}, {{r, -1.5}, {r, base}, {r * 1.08, base}, {r * 1.08, base + .4}, {r * .8, base + .5}}, 8, wall);
	const double low = base + .4, r0 = r * .78, r1 = r * .5;
	auto wide = [&](double t) { return r0 + (r1 - r0) * t; };
	if (s.toy) { // Stripes, like a stick of rock.
		const int bands = this->Round(12, 12, 6);
		for (int i = 0; i < bands; i++) {
			const double t0 = static_cast<double>(i) / bands, t1 = static_cast<double>(i + 1) / bands;
			b.Cylinder(UP * (low + (h - low) * t0), UP * (low + (h - low) * t1), wide(t0), wide(t1), sides, {Paint, i % 2 == 0 ? s.accent : look::WHITE}, false);
		}
	} else {
		b.Cylinder(UP * low, UP * h, r0, r1, sides, wall, false);
		for (double t : {.72, .80}) if (h > 35) b.Cylinder(UP * (low + (h - low) * t), UP * (low + (h - low) * (t + .045)), wide(t) + .05, wide(t + .045) + .05, sides, {Paint, look::WHITE}, false);
	}
	b.Turned(UP * h, {{r1, -1.6}, {r1 * 1.3, -1.1}, {r1 * 1.3, -.1}, {r1 * 1.42, 0}, {r1 * 1.42, .35}, {r1 * .8, .35}, {r1 * .8, -.8}, {0, -.8}}, sides, s.toy ? Finish{Paint, s.accent} : trim);
	if (b.Near()) {
		for (int i = 1; i < 7; i++) b.Cylinder(UP * (low + (h - low) * i / 8), UP * (low + (h - low) * i / 8 + .14), wide(i / 8.0) + .05, wide(i / 8.0) + .05, sides, {Paint, look::DARK}, false);
		const P3 foot{0, -r0 - .1, low}, top{0, -r1 - .1, h - 1.4}, side = RIGHT * .22;
		for (double k : {-1.0, 1.0}) b.Beam(foot + side * k, top + side * k, .05, .05, {Paint, look::DARK});
		const int rungs = std::min(60, static_cast<int>(h / .8));
		for (int i = 1; i < rungs; i++) { const P3 p = foot + (top - foot) * (static_cast<double>(i) / rungs); b.Beam(p - side, p + side, .05, .05, {Paint, look::DARK}); }
		b.Box({-.5, .02, 0}, {.5, .1, 2}, {Paint, s.accent}, "b", {0, -r * std::cos(PI / 8), 0}, RIGHT);
	}
	b.Mark(Anchor::Kind::Smoke, UP * (h + .4));
	if (h > 35) for (double k : {-1.0, 1.0}) b.Mark(Anchor::Kind::Lamp, {k * r1 * 1.4, 0, h});
}

/** Thin mast that burns gas. */
void Plant::Flare()
{
	const double r = std::min(hx, hy) - .3;
	b.Block({-r - .2, -r - .2, -1}, {r + .2, r + .2, .3}, {Concrete, {}}, "d");
	this->Lattice(UP * .3, r, .35, h - 4, 9, .16, look::WHITE);
	b.Cylinder(UP * .3, UP * h, .22, .22, this->Round(8, 6, 4), {Paint, IRON});
	b.Turned(UP * h, {{.22, -.6}, {.5, -.1}, {.5, .3}, {.3, .3}}, this->Round(10, 6, 4), {Paint, look::DARK});
	b.Mark(Anchor::Kind::Smoke, UP * (h + .5));
	b.Mark(Anchor::Kind::Lamp, UP * (h + .8));
}

void Plant::CoolingTower()
{
	const double r = std::min(hx, hy) - .5;
	const int sides = this->Round(36, 20, 10), rings = this->Round(12, 7, 4);
	auto wide = [&](double t) { return r * (.60 + .36 * std::pow(std::abs(t - .76) / .76, 1.8)); };
	const double low = 4;
	b.Turned({}, {{r + .3, -1.5}, {r + .3, .4}, {r - .7, .4}, {r - .7, .1}, {0, .1}}, sides, {Concrete, {}});
	b.Turned({}, {{r - .7, .25}, {0, .25}}, this->Round(20, 12, 6), {Paint, WATER});
	for (int k = 0; k < rings; k++) {
		const double t0 = static_cast<double>(k) / rings, t1 = static_cast<double>(k + 1) / rings, z0 = low + (h - low) * t0, z1 = low + (h - low) * t1;
		const bool band = k == rings - 1;
		b.Cylinder(UP * z0, UP * z1, wide(t0), wide(t1), sides, {Concrete, band ? Tint{.93, .56, .44} : Tint{.99, .95, .87}}, false);
		if (k * 2 >= rings) b.Turned({}, {{wide(t1) - .5, z1}, {wide(t0) - .5, z0}}, sides, {Concrete, {.72, .70, .68}}); // Inside.
	}
	b.Turned(UP * h, {{wide(1) + .02, -.4}, {wide(1) + .35, -.3}, {wide(1) + .35, .15}, {wide(1) - .5, .15}, {wide(1) - .5, -.4}}, sides, {Concrete, {.96, .92, .86}});
	b.Turned(UP * low, {{wide(0) - .7, .1}, {wide(0) + .15, -.25}, {wide(0) + .15, .5}}, sides, {Concrete, {.96, .92, .86}});
	b.Turned({}, {{wide(.55) - .5, low + (h - low) * .55}, {0, low + (h - low) * .55}}, this->Round(20, 12, 6), {Paint, IRON}); // So that nobody looks through it.
	const int legs = this->Round(24, 14, 8);
	for (int i = 0; i < legs; i++) {
		auto at = [&](double k, double q, double z) { const double a = 2 * PI * k / legs; return P3{q * std::cos(a), q * std::sin(a), z}; };
		b.Beam(at(i, r - .2, .2), at(i + .5, wide(0) - .15, low + .1), .4, .4, {Concrete, {}});
		b.Beam(at(i + 1, r - .2, .2), at(i + .5, wide(0) - .15, low + .1), .4, .4, {Concrete, {}});
	}
	b.Mark(Anchor::Kind::Smoke, UP * (h + 1));
	for (int i = 0; i < 4; i++) b.Mark(Anchor::Kind::Lamp, {(wide(1) + .5) * std::cos(PI / 2 * i), (wide(1) + .5) * std::sin(PI / 2 * i), h + .3});
}

void Plant::Tank()
{
	if (this->Is("basin")) return this->Basin();
	if (this->Is("fountain")) return this->Fountain();
	const double r = std::min(hx, hy) - 1.1;
	const int sides = this->Round(28, 16, 9);
	const Finish wall{Paint, s.cargo};
	b.Turned({}, {{r + .5, -1.5}, {r + .5, .25}, {r, .25}}, sides, {Concrete, {}});

	if (this->Is("charging")) { // A battery as large as a house.
		const double cap = h * .72;
		b.Cylinder({}, UP * cap, r, r, sides, {Paint, {.22, .24, .30}}, false);
		b.Cylinder(UP * cap, UP * h, r + .02, r + .02, sides, {Paint, GOLD});
		b.Cylinder(UP * h, UP * (h + 1), r * .35, r * .35, this->Round(14, 8, 5), {Paint, STEEL});
		b.Cylinder(UP * (cap * .3), UP * (cap * .42), r + .04, r + .04, sides, {Paint, TOYS[0]}, false);
		b.Block({-.22, -r - .16, cap * .55}, {.22, -r + .4, cap * .95}, {Paint, look::WHITE});
		b.Block({-.7, -r - .15, cap * .70}, {.7, -r + .4, cap * .80}, {Paint, look::WHITE});
		b.Mark(Anchor::Kind::Lamp, UP * (h + 1.1));
		return;
	}
	if (this->Is("mixing")) { // A glass with a straw.
		b.Turned({}, {{r * .74, .2}, {r, h}, {r * .94, h}, {r * .90, h - .7}}, sides, {Paint, {.80, .93, .90}});
		b.Turned({}, {{r * .92, h - .7}, {0, h - .7}}, sides, wall);
		for (double t : {.3, .55}) b.Cylinder(UP * (h * t), UP * (h * (t + .13)), r * (.74 + .26 * t) + .06, r * (.74 + .26 * (t + .13)) + .06, sides, {Paint, t < .5 ? s.accent : TOYS[5]}, false);
		const P3 low{-.8, 0, h - 1}, bend{1.2, 0, h + 3.4};
		b.Cylinder(low, bend, .3, .3, this->Round(9, 6, 4), {Paint, TOYS[0]});
		b.Cylinder(bend, bend + P3{2.0, 0, .9}, .3, .3, this->Round(9, 6, 4), {Paint, TOYS[0]});
		for (int i = 0; i < 5; i++) { // Ice and bubbles.
			const P3 c{(r * .55) * std::cos(i * 1.3 + 2), (r * .55) * std::sin(i * 1.3 + 2), h - .6};
			b.Ball(c, P3{.7, .7, .7} * (.6 + .12 * i), this->Round(8, 6, 4), {Paint, look::WHITE});
		}
		return;
	}
	const double top = h - 1.0;
	b.Cylinder({}, UP * top, r, r, sides, wall, false);
	b.Turned(UP * top, {{r + .12, -.15}, {r + .12, .1}, {.6, r * .16}, {0, r * .16}}, sides, {Paint, s.toy ? s.accent : s.cargo * .92});
	b.Cylinder(UP * (top * .62), UP * (top * .78), r + .03, r + .03, sides, {Paint, s.accent}, false); // Coloured band.
	if (!b.Far()) for (double t : {.3, .6, .8}) b.Cylinder(UP * (top * t), UP * (top * t + .12), r + .07, r + .07, sides, {Paint, s.cargo * .8}, false);
	this->Stairs(UP * .2, r, top - .2, s.toy ? look::WHITE : IRON);
	if (b.Near()) { // Railing around the roof.
		for (int i = 0; i < sides; i++) {
			auto at = [&](int k) { const double a = 2 * PI * k / sides; return P3{r * std::cos(a), r * std::sin(a), top + .1}; };
			b.Beam(at(i) + UP * .9, at(i + 1) + UP * .9, .05, .05, {Paint, look::WHITE});
			if (i % 2 == 0) b.Beam(at(i), at(i) + UP * .9, .05, .05, {Paint, look::WHITE});
		}
		b.Cylinder(UP * (top + r * .15), UP * (top + r * .15 + .8), .3, .3, 8, {Paint, STEEL});
	}
	/* Pipe with a wheel. */
	const double x = r + .55;
	for (double k : {-.5, .5}) {
		b.Cylinder({k * 1.2 + x * .35, -r - .3, -.5}, {k * 1.2 + x * .35, -r - .3, 1.3}, .2, .2, this->Round(8, 6, 4), {Paint, s.accent});
		if (!b.Far()) b.Beam({k * 1.2 + x * .35, -r - .4, 1.2}, {k * 1.2 + x * .35, -r + 1.2, 1.2}, .34, .34, {Paint, s.accent});
	}
	const P3 v{x * .35 + .6, -r - .3, 1.55};
	b.Start(Motion::Turn, v, UP, 8);
	this->Wheel(v, UP, .38, 4, RED, .09);
	b.Stop();
	b.Mark(Anchor::Kind::Lamp, {0, -r - .2, top});
	if (this->Is("cola")) { // A straw, of course.
		b.Cylinder({r * .3, 0, top}, {r * .55, 0, top + 4.4}, .32, .32, this->Round(9, 6, 4), {Paint, look::WHITE});
		b.Cylinder({r * .55, 0, top + 4.4}, {r * .55 + 1.9, 0, top + 5.1}, .32, .32, this->Round(9, 6, 4), {Paint, TOYS[0]});
	}
	if (this->Is("soap")) for (int i = 0; i < 9; i++) b.Ball({r * .6 * std::cos(i * 2.4) * (i % 3 + 1) / 3, r * .6 * std::sin(i * 2.4) * (i % 3 + 1) / 3, top + .9}, P3{1, 1, 1} * (.6 + .12 * (i % 4)), this->Round(10, 6, 4), {Paint, i % 2 == 0 ? look::WHITE : s.cargo});
}

/** Open water with an arm that goes round. */
void Plant::Basin()
{
	const double r = std::min(hx, hy) - .8, top = std::min(h, 2.6);
	const int sides = this->Round(32, 18, 10);
	b.Turned({}, {{r, -1.5}, {r, top}, {r - .5, top}, {r - .5, top - .7}}, sides, {Concrete, {.98, .94, .86}});
	b.Turned({}, {{r - .45, top - .6}, {0, top - .6}}, sides, {Paint, WATER});
	b.Cylinder(UP * (top - 1), UP * (top + 1.1), .7, .55, this->Round(12, 8, 5), {Plaster, look::STONE});
	/* The house on the island in the middle has a pointed roof. */
	b.Cylinder(UP * (top + 1.1), UP * (top + 2.4), .5, .5, this->Round(8, 6, 4), {Paint, look::WHITE});
	b.Spire(0, 0, .85, top + 2.4, top + 3.3, s.roof, 8);
	b.Start(Motion::Turn, UP * (top + .5), UP, 40);
	b.Beam({.3, 0, top + .5}, {r - .2, 0, top + .5}, .8, .14, {Boards, TIMBER});
	b.Beam({-r + .8, 0, top - .1}, {-.3, 0, top - .1}, .2, .5, {Paint, s.accent});
	if (!b.Far()) {
		for (double y : {-.35, .35}) b.Rail({.6, y, top + .55}, {r - .4, y, top + .55}, .85, look::WHITE);
		this->Drum({r - .25, -.3, top + .2}, {r - .25, .3, top + .2}, .22, this->Round(9, 6, 4), {Paint, look::DARK});
	}
	b.Stop();
	this->Stairs(UP * .1, r, top - .1, look::WHITE);
}

/** Coloured plastic that jumps out of a bowl. */
void Plant::Fountain()
{
	const double r = std::min(hx, hy) - .8;
	const int sides = this->Round(28, 16, 9);
	const size_t first = this->plan.Pick(5);
	b.Turned({}, {{r, -1.5}, {r, .9}, {r + .15, 1.0}, {r + .15, 1.3}, {r - .5, 1.3}, {r - .5, .8}}, sides, {Paint, look::WHITE});
	b.Turned({}, {{r - .4, .95}, {0, .95}}, sides, {Paint, TOYS[first]});
	b.Turned({}, {{1.2, .8}, {.8, 2.2}, {2.6, 2.7}, {2.7, 3.0}, {0, 2.9}}, sides, {Paint, look::WHITE});
	for (int i = 0; i < 6; i++) { // Bows in many colours.
		const double a = 2 * PI * i / 6;
		const P3 d{std::cos(a), std::sin(a), 0};
		P3 last = UP * 3.0 + d * .4;
		const int steps = this->Round(8, 5, 3);
		for (int k = 1; k <= steps; k++) {
			const double t = static_cast<double>(k) / steps;
			const P3 next = d * (.4 + (r - 2) * t) + UP * (3.0 + 7.2 * t - 9.3 * t * t);
			b.Cylinder(last, next, .3 + .06 * t, .3 + .06 * t, this->Round(8, 6, 4), {Paint, TOYS[(first + i) % 6]}, k == steps);
			last = next;
		}
	}
	b.Start(Motion::Slide, UP * 4.2, UP, 2.4, .7);
	b.Turned(UP * 2.2, {{.55, 0}, {.4, 2.2}, {.9, 2.9}, {.7, 3.6}, {0, 3.9}}, this->Round(12, 8, 5), {Paint, TOYS[(first + 2) % 6]});
	b.Stop();
	for (int i = 0; b.Near() && i < 8; i++) b.Ball({(r - 1.2) * std::cos(i * .8), (r - 1.2) * std::sin(i * .8), 1.05}, {.35, .35, .3}, 7, {Paint, TOYS[(first + i) % 6]});
}

void Plant::Column()
{
	if (this->kind == IndustryKind::WaterTower) return this->WaterTower();
	const double r = std::min(hx, hy) * .45;
	const int sides = this->Round(18, 10, 6);
	if (s.toy) {
		const Tint c = this->Is("toffee") ? Tint{.80, .48, .22} : this->Is("bubble") ? TOYS[4] : TOYS[0];
		b.Turned({}, {{r * 1.5, -1.5}, {r * 1.5, .5}, {r, .9}}, sides, {Paint, look::WHITE});
		const int bands = this->Round(11, 9, 5);
		for (int i = 0; i < bands; i++) b.Cylinder(UP * (.9 + (h - .9) * i / bands), UP * (.9 + (h - .9) * (i + 1) / bands), r, r, sides, {Paint, i % 2 == 0 ? c : look::WHITE}, i == bands - 1);
		if (this->Is("bubble")) {
			b.Turned(UP * h, {{r, -.5}, {r * 1.9, 1.4}, {r * 1.75, 1.4}, {r * .9, 0}, {0, 0}}, sides, {Paint, GOLD});
			b.Start(Motion::Slide, UP * (h + 1.6), UP, 3.2, .8);
			for (int i = 0; i < 6; i++) b.Ball({r * .9 * std::cos(i * 2.4), r * .9 * std::sin(i * 2.4), h + 1.2 + i * .75}, P3{1, 1, 1} * (.75 - .06 * i), this->Round(12, 8, 5), {Paint, {.80 + .03 * (i % 3), .93, .99}});
			b.Stop();
			b.Mark(Anchor::Kind::Smoke, UP * (h + 1.5));
		} else {
			this->Ring(UP * (h * .7), r + 1, look::WHITE);
			this->Sweet(UP * h, 2.6, 1.4, c, 9);
		}
		return;
	}
	const Finish steel{Paint, {.90, .90, .86}};
	b.Turned({}, {{r * 1.5, -1.5}, {r * 1.5, .5}, {r * 1.2, .5}, {r, 2.4}}, sides, {Concrete, {}});
	b.Cylinder(UP * 2.4, UP * (h - 1), r, r * .85, sides, steel, false);
	b.Turned(UP * (h - 1), {{r * .85, 0}, {r * .6, .8}, {0, 1.1}}, sides, steel);
	const int floors = b.Far() ? 2 : 5;
	for (int i = 1; i <= floors; i++) {
		const double z = h * i / (floors + .4);
		this->Ring(UP * z, r + 1.05, s.accent);
		if (!b.Far()) b.Cylinder(UP * (z + 1.4), UP * (z + 1.9), r + .03, r + .03, sides, {Paint, s.accent}, false);
	}
	for (double t : {.2, .5, .9}) b.Mark(Anchor::Kind::Lamp, {0, -r - 1, h * t + 1.2});
	/* Pipes that run down beside it. */
	for (int i = 0; i < (b.Far() ? 1 : 3); i++) {
		const double a = PI * .15 + i * .55, q = r + .45, z = h * (.95 - .17 * i);
		const P3 p{q * std::cos(a), q * std::sin(a), 0};
		b.Cylinder(p - UP * .5, p + UP * z, .24, .24, this->Round(8, 6, 4), {Paint, i == 1 ? RED : STEEL});
		b.Beam(p + UP * (z - .2), P3{0, 0, z - .2}, .42, .42, {Paint, i == 1 ? RED : STEEL});
	}
	this->Ladder({0, -r - .05, .5}, -AWAY, h - 3, look::WHITE);
	b.Mark(Anchor::Kind::Smoke, UP * (h + .3));
}

void Plant::WaterTower()
{
	const double r = std::min(hx, hy) - 1.4, low = h * .56, top = h - 3.2;
	const int legs = 6, sides = this->Round(20, 12, 7);
	auto at = [&](int i, double q, double z) { const double a = 2 * PI * i / legs; return P3{q * std::cos(a), q * std::sin(a), z}; };
	this->Yard(true);
	for (int i = 0; i < legs; i++) {
		b.Beam(at(i, r + .5, this->place.Ground((r + .5) * std::cos(2 * PI * i / legs), (r + .5) * std::sin(2 * PI * i / legs)) - .5), at(i, r - .5, low), .42, .42, {Paint, s.accent});
		for (int k = 0; !b.Far() && k < 2; k++) {
			const double z0 = low * k / 2, z1 = low * (k + 1) / 2, q0 = r + .5 - .5 * k, q1 = r - .5 * k;
			if (k == 0) b.Beam(at(i, q1, z1), at(i + 1, q1, z1), .24, .24, {Paint, s.accent});
			b.Beam(at(i, q0, z0 + .2), at(i + 1, q1, z1), .14, .14, {Paint, s.accent});
			b.Beam(at(i + 1, q0, z0 + .2), at(i, q1, z1), .14, .14, {Paint, s.accent});
		}
	}
	b.Cylinder(-UP * .5, UP * low, .55, .55, this->Round(10, 6, 4), {Paint, STEEL});
	b.Turned({}, {{.5, low - 1}, {r - .3, low}, {r - .3, low + .3}}, sides, {Paint, IRON});
	this->Ring(UP * (low + .2), r + 1.0, look::WHITE);
	b.Cylinder(UP * (low + .2), UP * top, r - .2, r - .2, sides, s.wall, false);
	if (!b.Far()) for (double t : {.12, .5, .88}) b.Cylinder(UP * (low + (top - low) * t), UP * (low + (top - low) * t + .16), r - .14, r - .14, sides, {Paint, IRON}, false);
	b.Spire(0, 0, r + .45, top, h, s.roof, sides);
	b.Ball(UP * (h + .2), {.3, .3, .35}, 6, {Paint, GOLD});
	this->Ladder({0, -r - .3, .2}, -AWAY, low, look::WHITE);
	b.Mark(Anchor::Kind::Lamp, {0, -r - .9, low + 1.4});
	if (b.Near()) for (int i = 0; i < 4; i++) b.Bush(this->Ground((i % 2 == 0 ? -1 : 1) * (hx - .9), (i < 2 ? -1 : 1) * (hy - .9)), .9);
}

/** Blast furnace: a round tower with pipes, and a skip that climbs to its top. */
void Plant::Furnace()
{
	this->Yard(true);
	const double r = std::min(hx, hy) * .42;
	const int sides = this->Round(20, 12, 7);
	const P3 c{1.2, 0, 0};
	const Tint shell{.80, .44, .32};
	b.Block(c + P3{-r - 1.4, -r - 1.4, -1.5}, c + P3{r + 1.4, r + 1.4, 3.6}, s.wall, "d");
	if (!b.Far()) b.Block(c + P3{-r - 1.6, -r - 1.6, 3.4}, c + P3{r + 1.6, r + 1.6, 3.75}, {Plaster, look::STONE});
	for (int i = 0; i < 4; i++) { // Arches where the iron runs out. They glow at night.
		const P3 u = i == 0 ? RIGHT : i == 1 ? AWAY : i == 2 ? -RIGHT : -AWAY, n = Cross(u, UP);
		b.Box({-1, .02, .2}, {1, .06, 2.4}, {Glow, {1, .55, .18}}, "bd", c + n * (r + 1.4), u);
		b.Mark(Anchor::Kind::Lamp, c + n * (r + 2) + UP * 1.4);
	}
	b.Turned(c, {{r * .95, 3.6}, {r * 1.12, h * .30}, {r * .62, h * .72}, {r * .62, h * .80}}, sides, {Paint, shell});
	if (!b.Far()) for (double t : {.16, .24, .30, .42, .54, .66}) {
		const double q = t < .30 ? r * (.95 + .17 * t / .3) : r * (1.12 - .5 * (t - .30) / .42);
		b.Cylinder(c + UP * (h * t), c + UP * (h * t + .25), q + .1, q + .08, sides, {Paint, shell * .8}, false);
	}
	b.Turned(c, {{r * .62, h * .8}, {r * .85, h * .81}, {r * .85, h * .86}, {r * .3, h * .93}, {r * .3, h * .96}, {0, h * .96}}, sides, {Paint, IRON});
	for (double t : {.36, .60, .81}) this->Ring(c + UP * (h * t), r * (t < .5 ? 1.45 : 1.15), t > .7 ? s.accent : IRON);
	for (int i = 0; i < 4; i++) { // Frame around it.
		const double x = i % 2 == 0 ? -1 : 1, y = i < 2 ? -1 : 1;
		b.Beam(c + P3{x * (r + 1), y * (r + 1), 3.6}, c + P3{x * r * .72, y * r * .72, h * .81}, .34, .34, {Paint, s.accent * .85});
	}
	/* The large pipe goes over the top and down into the dust catcher. */
	const P3 d{1.2, hy - 1.9, 0}, up = c + UP * (h * .93);
	for (double x : {-1.0, 1.0}) {
		b.Cylinder(c + P3{x * r * .5, 0, h * .84}, up + P3{x * r * .5, 0, h * .06}, .42, .42, this->Round(9, 6, 4), {Paint, STEEL});
		b.Beam(up + P3{x * r * .5, 0, h * .055}, up + P3{0, .6, h * .055}, .7, .7, {Paint, STEEL});
	}
	b.Cylinder(up + P3{0, .4, h * .05}, d + UP * (h * .52), .62, .62, this->Round(10, 6, 4), {Paint, STEEL});
	b.Turned(d, {{.4, 2}, {1.5, 5}, {1.5, h * .42}, {.55, h * .53}, {0, h * .53}}, this->Round(14, 8, 5), {Paint, STEEL});
	for (double x : {-1.1, 1.1}) for (double y : {-.9, .9}) b.Beam(d + P3{x, y, -.6}, d + P3{x, y, 6}, .22, .22, {Paint, IRON});
	/* The track of the skip. */
	const P3 foot = this->Ground(-hx + .5, 0), top{c.x - r * .75, 0, h * .84}, way = top - foot;
	for (double y : {-.6, .6}) b.Beam(foot + AWAY * y - UP * .3, top + AWAY * y, .3, .5, {Paint, IRON});
	for (int i = 1; !b.Far() && i < 14; i++) b.Beam(foot + way * (i / 14.0) - AWAY * .6, foot + way * (i / 14.0) + AWAY * .6, .16, .16, {Paint, IRON});
	const P3 m = foot + way * .5, w = Unit(way), n = Unit(Cross(way, -AWAY)).z < 0 ? Unit(Cross(way, AWAY)) : Unit(Cross(way, -AWAY));
	b.Start(Motion::Slide, m, way, 24, Length(way) * .42);
	b.Beam(m - w * .9 + n * .85, m + w * .9 + n * .85, 1.0, .95, {Paint, s.accent});
	b.Beam(m - w * .7 + n * 1.35, m + w * .7 + n * 1.35, .8, .2, {Stone, {.5, .42, .38}});
	b.Stop();
	b.Mark(Anchor::Kind::Smoke, c + UP * (h + .5));
	b.Mark(Anchor::Kind::Lamp, c + UP * (h * .97));
	this->Goods(-hx + 1, hx - 1, -hy + .5, .08);
}

void Plant::PumpJack()
{
	const Tint c = s.toy ? TOYS[this->plan.Pick(6)] : s.accent;
	const int round = this->Round(12, 8, 5);
	double low = 0;
	for (double x : {-hx, 0.0, hx}) for (double y : {-hy, hy}) low = std::min(low, this->place.Ground(x, y));
	b.Block({-hx + .2, -hy * .62, low - .6}, {hx - .2, hy * .62, .3}, {Concrete, {}}, "d");
	const P3 pivot{.3, 0, h * .68};
	for (double x : {-1.2, 1.2}) for (double y : {-1.0, 1.0}) b.Beam({pivot.x + x, y, .3}, {pivot.x, y * .25, pivot.z}, .24, .24, {Paint, look::WHITE});
	if (!b.Far()) for (double x : {-.65, .65}) b.Beam({pivot.x + x, -.62, h * .34}, {pivot.x + x, .62, h * .34}, .14, .14, {Paint, look::WHITE});
	/* The beam nods. Its head is on the side of the well. */
	const double period = 5, reach = .24, head = hx * .74;
	b.Start(Motion::Swing, pivot, AWAY, period, reach);
	b.Beam(pivot + P3{-hx * .62, 0, .2}, pivot + P3{head, 0, .2}, .34, .55, {Paint, c});
	this->Drum(pivot - AWAY * .4, pivot + AWAY * .4, .28, round, {Paint, look::DARK});
	const int arc = this->Round(6, 4, 2);
	for (int i = 0; i < arc; i++) {
		auto at = [&](int k) { const double a = -.42 + .84 * k / arc; return pivot + P3{(head + .3) * std::cos(a), 0, (head + .3) * std::sin(a)}; };
		b.Beam(at(i), at(i + 1), .5, .75, {Paint, s.toy ? look::WHITE : c});
	}
	if (s.toy && !b.Far()) for (double y : {-.28, .28}) b.Ball(pivot + P3{head * .8, y, .55}, {.22, .12, .22}, 7, {Paint, look::DARK}); // It has eyes.
	b.Block(pivot + P3{-hx * .72, -.4, -.35}, pivot + P3{-hx * .5, .4, .6}, {Paint, look::DARK});
	b.Stop();
	/* Rod into the well. It hangs from the head, so it goes up and down with it. */
	const double x = pivot.x + head + .74;
	b.Start(Motion::Slide, {x, 0, 2.4}, -UP, period, -reach * head);
	b.Beam({x, 0, 1.6}, {x, 0, pivot.z + .5}, .09, .09, {Paint, STEEL});
	b.Stop();
	b.Turned({x, 0, 0}, {{.45, .2}, {.45, .5}, {.2, .6}, {.2, 1.7}, {.32, 1.8}, {.32, 2.1}, {0, 2.1}}, this->Round(9, 6, 4), {Paint, RED});
	if (!b.Far()) b.Beam({x, 0, 1.2}, {x, hy * .55, 1.2}, .2, .2, {Paint, STEEL});
	/* Crank with weights. Two rods lead from it to the tail of the beam. */
	const P3 crank{-hx * .52, 0, 2.0};
	const double tail = pivot.x - crank.x, lift = reach * tail;
	for (double y : {-.4, .4}) b.Beam({crank.x, y, .3}, {crank.x, y, 2.1}, .4, .25, {Paint, look::WHITE});
	b.Start(Motion::Turn, crank, -AWAY, period);
	this->Drum(crank - AWAY * .7, crank + AWAY * .7, .14, this->Round(8, 6, 4), {Paint, look::DARK});
	for (double y : {-.66, .66}) {
		b.Beam(crank + P3{-lift - .1, y, 0}, crank + P3{1.0, y, 0}, .14, .4, {Paint, c});
		this->Drum(crank + P3{.95, y - .1, 0}, crank + P3{.95, y + .1, 0}, .55, round, {Paint, s.toy ? TOYS[2] : look::DARK});
	}
	b.Stop();
	b.Start(Motion::Slide, crank, UP, period, -lift);
	for (double y : {-.86, .86}) b.Beam(crank + P3{-.05, y, -.1}, {crank.x - .05, y, pivot.z + .2}, .12, .2, {Paint, look::WHITE});
	b.Beam({crank.x - .05, -.9, pivot.z + .2}, {crank.x - .05, .9, pivot.z + .2}, .2, .2, {Paint, look::DARK});
	b.Stop();
	/* The motor. */
	const P3 motor{-hx + .75, 0, .3};
	b.Block(motor + P3{-.4, -.5, 0}, motor + P3{.35, .5, .85}, {Paint, STEEL}, "d");
	if (b.Near()) {
		b.Block(motor + P3{-.45, -.55, .85}, motor + P3{.4, .55, .95}, {Paint, look::DARK});
		const P3 q[] = {{-hx + .25, -hy + .15, 0}, {hx - .25, -hy + .15, 0}, {hx - .25, hy - .15, 0}, {-hx + .25, hy - .15, 0}};
		for (int i = 0; i < 4; i++) AddBoundary(b, this->place, 3, {q[i].x, q[i].y}, {q[(i + 1) % 4].x, q[(i + 1) % 4].y}, look::WHITE, true, false);
	}
	b.Mark(Anchor::Kind::Lamp, pivot + UP * .6);
}

void Plant::LogPile()
{
	/* Logs lie across, in rows that get shorter, between posts. */
	const double r = .48, half = hx - 1.0;
	const int piles = std::max(1, static_cast<int>(2 * (hy - .4) / 5.4));
	const double length = (2 * hy - .8) / piles;
	for (int p = 0; p < piles; p++) {
		const double y0 = -hy + .4 + length * p + .2, y1 = y0 + length - .4;
		const int most = static_cast<int>(2 * half / (2 * r)), rows = std::max(2, static_cast<int>((h - this->plan.Between(0, .4)) / (r * 1.75)));
		for (int k = 0; k < rows; k++) for (int i = 0; i < most - k; i++) {
			const bool shown = k == 0 ? i == 0 || i == most - 1 : k == rows - 1 || i == 0 || i == most - k - 1;
			const double x = -half + r * (1 + k) + i * 2 * r, z = r + k * r * 1.74 + (k == 0 ? this->place.Ground(x, (y0 + y1) / 2) * .3 : 0), shift = b.dice.Between(-.22, .22), q = r * b.dice.Between(.86, 1.02);
			const Tint c = PLAIN * b.dice.Between(.85, 1.15);
			if (b.Far()) {
				if (shown) b.Beam({x, y0, z}, {x, y1, z}, 2 * r, 2 * r, {Bark, c});
				else for (double y : {y0, y1}) b.Block({x - r * .8, y - .02, z - r * .8}, {x + r * .8, y + .02, z + r * .8}, {Plaster, {.93, .76, .52}}, "td");
				continue;
			}
			const int sides = b.Near() ? 9 : 5;
			for (double e : {-1.0, 1.0}) {
				const double y = (e < 0 ? y0 : y1) + shift;
				const P3 end{x, y, z}, in{x, shown ? (y0 + y1) / 2 + shift : y - e * .5, z};
				b.Cylinder(in, end, q, q, sides, {Bark, c}, false);
				b.Cylinder(end - AWAY * (e * .01), end, q, q, sides, {Plaster, Tint{.96, .80, .56} * b.dice.Between(.88, 1.05)}); // Fresh wood.
				if (b.Near()) b.Cylinder(end, end + AWAY * (e * .012), q * .45, q * .45, 7, {Plaster, {.80, .60, .40}});
			}
		}
		if (!b.Far()) for (double x : {-half - .15, half + .15}) for (double y : {y0 + .9, y1 - .9}) b.Beam(this->Ground(x, y) - UP * .6, this->Ground(x, y) + UP * 2.6, .2, .2, {Paint, look::TIMBERS[1]});
	}
}

void Plant::Silo()
{
	const double r = std::min(hx, hy) - .4;
	const int sides = this->Round(20, 12, 7);
	if (this->Is("maize")) { // Of slats, on short legs.
		b.Turned({}, {{r * .8, .4}, {r * .86, 1.0}, {r, h - 2}}, sides, {Boards, s.cargo});
		for (int i = 0; i < 6; i++) { const double a = PI / 3 * i; b.Beam(this->Ground(r * .7 * std::cos(a), r * .7 * std::sin(a)) - UP * .4, {r * .7 * std::cos(a), r * .7 * std::sin(a), .8}, .3, .3, {Paint, look::TIMBERS[1]}); }
		if (!b.Far()) for (double t : {.2, .5, .8}) b.Cylinder(UP * (1 + (h - 3) * t), UP * (1 + (h - 3) * t + .14), r * (.86 + .14 * t) + .06, r * (.86 + .14 * t) + .06, sides, {Paint, look::TIMBERS[1]}, false);
		b.Spire(0, 0, r + .5, h - 2, h + .4, s.roof, sides);
		return;
	}
	const bool food = this->kind == IndustryKind::FoodPlant || this->kind == IndustryKind::TropicFoodPlant;
	const Finish wall = food ? Finish{Paint, {.93, .93, .89}} : Finish{Boards, {.93, .88, .76}};
	const double top = h - r * .55;
	b.Turned({}, {{r + .2, -1.5}, {r + .2, .5}, {r, .5}}, sides, {Stone, {}});
	b.Cylinder(UP * .5, UP * top, r, r, sides, wall, false);
	if (!b.Far()) for (int i = 1; i < 7; i++) b.Cylinder(UP * (top * i / 7), UP * (top * i / 7 + .1), r + .05, r + .05, sides, {Paint, food ? s.accent : IRON}, false);
	b.Turned(UP * top, {{r + .18, -.12}, {r + .18, .1}, {r * .75, r * .42}, {r * .3, r * .56}, {0, r * .58}}, sides, food ? Finish{Paint, s.accent} : Finish{Paint, RED});
	b.Cylinder(UP * (top + r * .5), UP * (top + r * .5 + .6), .3, .3, this->Round(8, 6, 4), {Paint, STEEL});
	/* Covered ladder, and the pipe that fills it. */
	b.Block({-.45, -r - .55, .3}, {.45, -r + .3, top - .3}, {Paint, look::WHITE}, "b");
	if (b.Near()) for (int i = 0; i < static_cast<int>(top / 2.2); i++) b.Block({-.25, -r - .58, 1.2 + i * 2.2}, {.25, -r - .5, 2.0 + i * 2.2}, {Paint, look::DARK}, "b");
	b.Cylinder({r * .75, -r * .75, -.4}, {r * .75, -r * .75, top + .4}, .16, .16, this->Round(8, 6, 4), {Paint, STEEL});
	b.Beam({r * .75, -r * .75, top + .3}, {.1, -.1, top + r * .5 + .5}, .26, .26, {Paint, STEEL});
	b.Mark(Anchor::Kind::Lamp, {0, -r - .6, top});
}

/** Stands in the sea. The origin is on the surface of the water. */
void Plant::Rig()
{
	const double deck = h * .4, wide = hx - 1.5, leg = wide * .72;
	const Finish yellow = s.wall, white{Paint, look::WHITE};
	const int round = this->Round(14, 8, 5);
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) {
		const P3 c{x * leg, y * leg, 0};
		b.Cylinder(c - UP * 40, c + UP * 3, 1.7, 1.7, round, {Paint, RUST}, false);
		b.Cylinder(c + UP * 3, c + UP * deck, 1.7, 1.7, round, yellow, false);
		b.Cylinder(c + UP * 3, c + UP * 3.6, 2.0, 2.0, round, white, false);
		b.Mark(Anchor::Kind::Lamp, {x * (wide + .2), y * (wide + .2), deck + 1.4});
	}
	for (double k : {-1.0, 1.0}) {
		b.Beam({k * leg, -leg, 1}, {k * leg, leg, deck - 1}, .7, .7, yellow);
		b.Beam({k * leg, leg, 1}, {k * leg, -leg, deck - 1}, .7, .7, yellow);
		b.Beam({-leg, k * leg, 1}, {leg, k * leg, deck - 1}, .7, .7, yellow);
		b.Beam({leg, k * leg, 1}, {-leg, k * leg, deck - 1}, .7, .7, yellow);
	}
	b.Block({-wide, -wide, deck}, {wide, wide, deck + 1.3}, {Paint, {.52, .58, .62}});
	b.Block({-wide - .1, -wide - .1, deck + .8}, {wide + .1, wide + .1, deck + 1.32}, yellow, "td");
	const double z = deck + 1.3;
	const P3 q[] = {{-wide, -wide, z}, {wide, -wide, z}, {wide, wide, z}, {-wide, wide, z}};
	for (int i = 0; !b.Far() && i < 4; i++) for (int k = 0; k < 6; k++) b.Rail(q[i] + (q[(i + 1) % 4] - q[i]) * (k / 6.0), q[i] + (q[(i + 1) % 4] - q[i]) * ((k + 1) / 6.0), 1.0, look::WHITE);
	/* Rooms for the crew, with the place for helicopters on top. */
	Opening w;
	w.dress = false;
	w.sill = w.head = false;
	w.frame = s.accent;
	const double rw = wide * .8;
	Openings rows;
	for (int k = 0; k < 3; k++) rows = rows + Row(5, rw, z + .9 + k * 2.6, 1.3, 1.1, w);
	b.Body({-wide + .8, -wide + .8, z}, {-wide + .8 + rw, -wide + .8 + rw * .62, z + 7.9}, white, rows, {}, rows, {});
	for (int k = 1; !b.Far() && k < 3; k++) b.Block({-wide + .7, -wide + .7, z + 2.6 * k - .1}, {-wide + .9 + rw, -wide + .9 + rw * .62, z + 2.6 * k + .15}, {Paint, s.accent});
	const P3 pad{-wide + .8 + rw * .5, -wide + .8 + rw * .31, z + 7.9};
	b.Block(pad - P3{rw * .5, rw * .31, 0}, pad + P3{rw * .5, rw * .31, .2}, {Paint, STEEL}, "d");
	b.Cylinder(pad + UP * .2, pad + UP * .9, 2, 5.6, 8, {Paint, IRON});
	b.Turned(pad + UP * .9, {{6.2, -.1}, {6.2, .2}, {0, .2}}, this->Round(20, 12, 8), {Paint, {.30, .46, .42}});
	if (!b.Far()) {
		b.Turned(pad + UP * 1.12, {{4.8, 0}, {4.8, .02}, {4.3, .02}}, this->Round(20, 12, 8), {Paint, GOLD});
		for (double x : {-1.1, 1.1}) b.Block(pad + P3{x - .25, -1.8, 1.1}, pad + P3{x + .25, 1.8, 1.14}, white, "d");
		b.Block(pad + P3{-.9, -.25, 1.1}, pad + P3{.9, .25, 1.14}, white, "d");
	}
	/* The tower that drills. */
	const P3 t{wide * .38, wide * .25, z};
	b.Block(t + P3{-5, -5, 0}, t + P3{5, 5, 1.6}, {Paint, IRON}, "d");
	const double tower = h * 1.1;
	this->Lattice(t + UP * 1.6, 3.6, 1.0, tower, 7, .3, s.accent);
	b.Block(t + P3{-1.6, -1.6, tower + 1.5}, t + P3{1.6, 1.6, tower + 1.9}, white);
	b.Mark(Anchor::Kind::Lamp, t + UP * (tower + 2.2));
	b.Cylinder(t + UP * 1, t + UP * (tower * .55), .2, .2, this->Round(8, 6, 4), {Paint, STEEL});
	b.Start(Motion::Slide, t + UP * (tower * .55), UP, 14, tower * .22);
	b.Block(t + P3{-.7, -.5, tower * .5}, t + P3{.7, .5, tower * .6}, {Paint, GOLD});
	b.Stop();
	/* Tanks, crates and a crane that swings. */
	for (int i = 0; i < 3; i++) {
		const P3 c{-wide + 2.6 + i * 4.2, wide - 3, z};
		b.Cylinder(c, c + UP * 4.4, 1.7, 1.7, round, i == 1 ? yellow : white);
		if (!b.Far()) b.Cylinder(c + UP * 3, c + UP * 3.6, 1.73, 1.73, round, {Paint, s.accent}, false);
	}
	for (int i = 0; !b.Far() && i < 5; i++) b.Block({wide - 3.5, -wide + 1.5 + i * 2.7, z}, {wide - 1.2, -wide + 3.8 + i * 2.7, z + (i % 2 == 0 ? 2.3 : 1.4)}, {Paint, look::PAINTS[i]}, "d");
	for (int i = 0; !b.Far() && i < 9; i++) { // Pipes for the well.
		const double y = -wide * .28 + i % 5 * .55 + (i > 4 ? .27 : 0), up = z + (i > 4 ? .95 : .5);
		this->Drum({wide * .1, y, up}, {wide * .62, y, up}, .26, this->Round(9, 6, 4), {Paint, i % 3 == 0 ? RUST : STEEL});
	}
	const P3 crane{wide - 1.6, wide - 1.6, z};
	b.Cylinder(crane, crane + UP * 5, .8, .7, round, yellow);
	b.Start(Motion::Swing, crane + UP * 5, UP, 30, .8);
	b.Block(crane + P3{-1.2, -1, 5}, crane + P3{1.2, 1.2, 7}, yellow);
	b.Pane(crane + P3{-1, -1.02, 5.6}, crane + P3{1, -1.02, 5.6}, crane + P3{1, -1.02, 6.7}, crane + P3{-1, -1.02, 6.7}, true);
	const P3 tip = crane + P3{0, -10, 12};
	for (double x : {-.5, .5}) b.Beam(crane + P3{x, -.8, 6.2}, tip + RIGHT * (x * .4), .2, .3, yellow);
	b.Beam(tip, tip - UP * 5, .06, .06, {Paint, look::DARK});
	b.Block(tip + P3{-.25, -.25, -5.6}, tip + P3{.25, .25, -5}, {Paint, RED});
	b.Stop();
	/* The arm with the flame, away from the crew. */
	const P3 from{wide * .6, wide, z + .5}, flame{wide * .6, wide + 7, z + 9};
	for (double x : {-.5, .5}) b.Beam(from + RIGHT * x, flame, .22, .22, {Paint, s.accent});
	b.Beam(from + UP * 2, flame, .2, .2, white);
	b.Mark(Anchor::Kind::Smoke, flame + UP * .5);
	b.Mark(Anchor::Kind::Lamp, flame + UP * .6);
	/* Boat landing. */
	if (b.Near()) this->Ladder({-leg, -leg - 1.7, -1}, -AWAY, deck + 1, look::WHITE);
}

void Plant::Lighthouse()
{
	const double r = std::min(hx, hy) * .74, top = h * .82;
	const int sides = this->Round(24, 14, 8), bands = 5;
	auto wide = [&](double t) { return r * (1 - .42 * std::pow(t, .8)); };
	b.Turned({}, {{r + .7, -1.8}, {r + .7, .3}, {r + .1, .5}}, sides, {Stone, {}});
	for (int i = 0; i < bands; i++) {
		const double t0 = static_cast<double>(i) / bands, t1 = static_cast<double>(i + 1) / bands;
		b.Cylinder(UP * (top * t0), UP * (top * t1), wide(t0), wide(t1), sides, {Plaster, i % 2 == 0 ? look::WHITE : RED}, false);
	}
	if (!b.Far()) for (int i = 0; i < 4; i++) { // Windows go round with the stairs.
		const double a = -PI / 2 + i * .9, t = (i + .7) / 4.6;
		const P3 n{std::cos(a), std::sin(a), 0};
		if (i > 0) b.Attic(n * (wide(t) - .12), Cross(UP, n), 0, top * t, .7, 1.1, look::WHITE, true);
	}
	b.Box({-.65, 0, .3}, {.65, .5, 2.7}, {Stone, {}}, "b", {0, -r + .1, 0}, RIGHT);
	b.Box({-.48, .5, .4}, {.48, .55, 2.45}, {Paint, look::DOORS[0]}, "b", {0, -r + .1, 0}, RIGHT);
	b.Turned(UP * top, {{wide(1), -.7}, {wide(1) + .8, -.1}}, sides, {Plaster, look::WHITE});
	this->Ring(UP * top, wide(1) + .95, look::DARK);
	const double glass = h - top - 1.6;
	const P3 lamp = UP * (top + .3 + glass / 2);
	b.Start(Motion::Turn, lamp, UP, 10);
	b.Turned(lamp, {{.2, -glass * .4}, {.62, -glass * .15}, {.62, glass * .15}, {.2, glass * .4}, {0, glass * .4}}, this->Round(10, 8, 5), {Glow, {1, .92, .66}});
	b.Beam(lamp - AWAY * .75, lamp + AWAY * .75, .5, .5, {Glow, {1, .96, .80}});
	b.Stop();
	const int bars = this->Round(8, 6, 4);
	for (int i = 0; i < bars; i++) { const double a = 2 * PI * i / bars; const P3 p{1.25 * std::cos(a), 1.25 * std::sin(a), top}; b.Beam(p, p + UP * (glass + .5), .1, .1, {Paint, look::WHITE}); }
	b.Turned(UP * top, {{1.35, .05}, {1.35, .5}, {0, .5}}, this->Round(16, 10, 6), {Plaster, look::WHITE});
	b.Turned(UP * (top + glass + .4), {{1.7, 0}, {1.6, .3}, {.9, .95}, {0, 1.3}}, this->Round(16, 10, 6), {Paint, RED});
	b.Ball(UP * (h + .3), {.22, .22, .3}, 6, {Paint, GOLD});
	b.Mark(Anchor::Kind::Lamp, lamp);
	for (int i = 0; b.Near() && i < 6; i++) { // Rocks and grass at the foot.
		const double a = i * 1.1 + .3;
		const P3 p = this->Ground((r + .75) * std::cos(a), (r + .75) * std::sin(a));
		if (i % 2 == 0) b.Ball(p, {.5, .42, .35}, 6, {Stone, {.86, .84, .82}}); else b.Bush(p, .6);
	}
}

void Plant::Transmitter()
{
	const int parts = 5;
	for (int i = 0; i < parts; i++) this->Lattice(UP * (h * i / parts), 1.3 - .2 * i, 1.3 - .2 * (i + 1), h / parts, b.Near() ? 5 : 3, .17, i % 2 == 0 ? RED : look::WHITE);
	for (int i = 0; i < 4; i++) {
		const double x = i % 2 == 0 ? -1.3 : 1.3, y = i < 2 ? -1.3 : 1.3;
		b.Block({x - .5, y - .5, this->place.Ground(x, y) - 1}, {x + .5, y + .5, .3}, {Concrete, {}}, "d");
	}
	for (int i = 0; i < 4; i++) { // Dishes.
		const double a = 1.3 + i * 1.7, z = h * (.62 + .09 * i);
		const P3 n{std::cos(a), std::sin(a), .1}, c = P3{0, 0, z} + n * .7;
		b.Cylinder(c, c + n * .5, .25, .95, this->Round(12, 8, 5), {Paint, look::WHITE});
		if (b.Near()) b.Beam(c + n * .5, c + n * 1.0, .07, .07, {Paint, look::DARK});
	}
	b.Cylinder(UP * h, UP * (h + 5), .1, .04, this->Round(8, 6, 4), {Paint, look::WHITE});
	for (double t : {.5, 1.0}) b.Mark(Anchor::Kind::Lamp, UP * (h * t + (t == 1 ? 5.1 : 0)));
	/* Hut for the machines. */
	b.Block({.7, -hy + .3, -1.2}, {hx - .1, -.7, 2.3}, {BrickRed, {}}, "d");
	const P3 roof[] = {{.5, -hy + .1, 2.35}, {hx + .1, -hy + .1, 2.35}, {hx + .1, -.5, 2.7}, {.5, -.5, 2.7}};
	b.Slab(roof, .15, Slate, look::WHITE);
	b.Box({-.4, .02, 0}, {.4, .06, 1.95}, {Paint, look::DOORS[0]}, "b", {1.7, -hy + .3, 0}, RIGHT);
}

void Plant::Add(BuildingKind building)
{
	switch (building) {
		case BuildingKind::House: this->House(); break;
		case BuildingKind::Mill: this->Mill(); break;
		case BuildingKind::Barn: this->Barn(); break;
		case BuildingKind::Silo: this->Silo(); break;
		case BuildingKind::Warehouse: this->Warehouse(); break;
		case BuildingKind::Hall: this->Hall(); break;
		case BuildingKind::Shed: this->Shed(); break;
		case BuildingKind::Headframe: this->Headframe(); break;
		case BuildingKind::Heap: this->Heap(); break;
		case BuildingKind::Chimney: this->Chimney(); break;
		case BuildingKind::CoolingTower: this->CoolingTower(); break;
		case BuildingKind::Tank: this->Tank(); break;
		case BuildingKind::Column: this->Column(); break;
		case BuildingKind::Furnace: this->Furnace(); break;
		case BuildingKind::PumpJack: this->PumpJack(); break;
		case BuildingKind::LogPile: this->LogPile(); break;
		case BuildingKind::Cabin: this->Cabin(); break;
		case BuildingKind::RigPlatform: this->Rig(); break;
		case BuildingKind::Bank: this->Bank(); break;
		case BuildingKind::Headquarters: this->Headquarters(); break;
		case BuildingKind::Lighthouse: this->Lighthouse(); break;
		case BuildingKind::Transmitter: this->Transmitter(); break;
		case BuildingKind::End: break;
	}
}

} // namespace

Model BuildBuilding(IndustryKind kind, const Building &building, uint64_t seed, const Place &place, Detail detail)
{
	Builder b(detail, seed);
	b.snow = place.snow;
	Plant(b, kind, building, seed, place).Add(building.kind);
	return std::move(b.model);
}

/* ---- In the world. ---- */

uint64_t SeedOf(const Building &building)
{
	const auto part = [](double v) { return static_cast<uint64_t>(static_cast<int64_t>(std::floor(v * 4))); };
	uint64_t h = static_cast<uint64_t>(building.kind);
	for (uint64_t v : {part(building.pos.x), part(building.pos.z)}) h = (h ^ v) * 0xBF58476D1CE4E5B9ull, h ^= h >> 31;
	return h;
}

Place PlaceOf(const World &world, const Building &building)
{
	const Vec2 along = FromHeading(building.heading), left = LeftOf(along);
	Place place;
	place.half_x = building.half_size.x;
	place.half_y = building.half_size.z;
	place.front = 0;
	if (building.kind == BuildingKind::RigPlatform) return place;
	const double height = world.Ground().PeekHeightAt(building.pos);
	place.ground = [&world, pos = building.pos, along, left, height](double x, double y) { return world.Ground().PeekHeightAt(pos + along * x + left * y) - height; };
	const Land &land = world.GetLand();
	place.snow = land.GetClimate() == Climate::Arctic && height > land.SnowLine();
	return place;
}

IndustryKind IndustryOf(const World &world, uint32_t building)
{
	for (const Industry &i : world.Industries()) {
		if (!i.closed && std::find(i.buildings.begin(), i.buildings.end(), building) != i.buildings.end()) return i.kind;
	}
	return IndustryKind::End;
}

Model BuildBuilding(const World &world, uint32_t building, Detail detail)
{
	const Building &b = world.Buildings()[building];
	return BuildBuilding(IndustryOf(world, building), b, SeedOf(b), PlaceOf(world, b), detail);
}

} // namespace rf::art
