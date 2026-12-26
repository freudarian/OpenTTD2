/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file stations.cpp Rules for stations, stops, depots and waypoints. */

#include "stations.h"

#include "sim/world.h"

namespace rf::art {

using enum Material;

namespace {

using Region = StopStyle::Region;
using Motion = Piece::Motion;

constexpr Tint GOLD{.95, .75, .35}, STEEL{.72, .76, .78}, IRON{.30, .34, .38}, TIMBER{.62, .45, .32}, RED{.85, .22, .17}, ASPHALT{.42, .43, .46};
constexpr Tint TOYS[] = {{.90, .25, .22}, {.25, .50, .85}, {.98, .80, .25}, {.35, .70, .38}, {.95, .55, .75}, {.97, .55, .22}};
constexpr double TOP = .75, EDGE = 1.75, BACK = 6.2; ///< Of platforms: height, and distances from the track.

/** Walls and roof that belong together. */
struct Scheme {
	Finish wall, roof;
	Tint door;
};

class Halt {
public:
	Halt(Builder &b, const StopStyle &s, uint64_t seed, const Place &place) : b(b), s(s), plan(seed * 0xA24BAED4963EE407ull | 1), place(place), half(s.length / 2), whole(b.bend), look(this->Choose()) {}

	void Station();
	void RailDepot();
	void Waypoint();
	void BusStop();
	void TruckStop();
	void RoadDepot();

private:
	Builder &b;
	const StopStyle &s;
	Dice plan;
	const Place &place;
	const double half;
	const std::function<P3(P3)> whole; ///< Follows the track.
	const Scheme look;

	Scheme Choose();
	bool Chance(double p) { return this->plan.Next() < p; }
	int Round(int near, int middle, int far) const { return b.Near() ? near : b.Far() ? far : middle; }
	double Lowest(double x0, double x1, double y0, double y1) const;

	/** What follows is straight, and stands on the track at one place. */
	void Stiff(double x);
	void Follow() { b.bend = this->whole; }

	void Strip(double y0, double y1, double z0, double z1, Finish top, Finish side, double step);
	void Board(P3 at, P3 u, double width, double height, Tint colour, bool frame);
	void LampPost(P3 foot, double height, bool two);
	void Bench(P3 at, bool back);
	void Planter(P3 at, double width);
	void Luggage(P3 at);
	void Canopy(double x0, double x1, int bays);
	void Building(double middle);
	void Clock(P3 at, P3 out, double r);
	void Crates(P3 at, int count);
};

Scheme Halt::Choose()
{
	const Tint door = s.paint;
	const size_t pick = this->plan.Pick(3);
	switch (s.region) {
		case Region::Arctic: return pick == 0 ? Scheme{{Boards, {.74, .28, .24}}, {Slate, {}}, door} : pick == 1 ? Scheme{{Boards, {.95, .80, .50}}, {Slate, {}}, door} : Scheme{{Stone, {}}, {Slate, {}}, door};
		case Region::Tropic: return pick == 0 ? Scheme{{Plaster, {.98, .80, .50}}, {Clay, {}}, door} : pick == 1 ? Scheme{{Plaster, {.98, .74, .62}}, {Clay, {}}, door} : Scheme{{Plaster, look::WHITE}, {Clay, {}}, door};
		case Region::Toyland: return {{Plaster, pick == 0 ? Tint{.99, .72, .80} : pick == 1 ? Tint{.62, .82, .95} : Tint{1, .90, .55}}, {Paint, TOYS[pick]}, TOYS[(pick + 2) % 6]};
		default: return pick == 0 ? Scheme{{BrickRed, {}}, {Slate, {}}, door} : pick == 1 ? Scheme{{BrickBuff, {}}, {Slate, {}}, door} : Scheme{{Plaster, look::PLASTERS[0]}, {Clay, {}}, door};
	}
}

double Halt::Lowest(double x0, double x1, double y0, double y1) const
{
	double low = 0;
	const int steps = std::max(2, static_cast<int>((x1 - x0) / 4));
	for (int i = 0; i <= steps; i++) for (double y : {y0, y1}) low = std::min(low, this->place.Ground(x0 + (x1 - x0) * i / steps, y));
	return low;
}

void Halt::Stiff(double x)
{
	if (!this->whole) return;
	const P3 o = this->whole({x, 0, 0}), u = Unit(this->whole({x + .5, 0, 0}) - this->whole({x - .5, 0, 0})), v = Unit(this->whole({x, 1, 0}) - o), w = Cross(u, v);
	b.bend = [=](P3 p) { return o + u * (p.x - x) + v * p.y + w * p.z; };
}

/** Long block that follows the track. */
void Halt::Strip(double y0, double y1, double z0, double z1, Finish top, Finish side, double step)
{
	const int count = std::max(1, static_cast<int>(std::lround(2 * this->half / (b.Far() ? step * 3 : step))));
	for (int i = 0; i < count; i++) b.Block({-this->half + 2 * this->half * i / count, y0, z0}, {-this->half + 2 * this->half * (i + 1) / count, y1, z1}, side, i == 0 ? (count == 1 ? "td" : "tdr") : i == count - 1 ? "tdl" : "tdlr");
	for (int i = 0; i < count; i++) b.Block({-this->half + 2 * this->half * i / count, y0, z0}, {-this->half + 2 * this->half * (i + 1) / count, y1, z1}, top, "fblrd");
}

/** Sign with letters of a language that nobody needs to translate. */
void Halt::Board(P3 at, P3 u, double width, double height, Tint colour, bool frame)
{
	b.Box({-width / 2, 0, 0}, {width / 2, .06, height}, {Paint, colour}, "b", at, u);
	b.Box({-width / 2, 0, 0}, {width / 2, .06, height}, {Paint, colour}, "b", at, -u);
	if (!b.Near()) return;
	for (P3 way : {u, -u}) {
		if (frame) b.Box({-width / 2 + .07, .06, .07}, {width / 2 - .07, .075, height - .07}, {Paint, look::WHITE}, "b", at, way);
		const int letters = std::max(3, static_cast<int>(width / (height * .5)) - 1);
		for (int i = 0; i < letters; i++) {
			const double x = -width / 2 + .16 + (width - .32) * i / letters;
			b.Box({x, .07, height * .3}, {x + (width - .32) / letters * .6, .09, height * (i == 0 ? .75 : .64)}, {Paint, frame ? colour : look::WHITE}, "b", at, way);
		}
	}
}

void Halt::LampPost(P3 foot, double height, bool two)
{
	for (double k : {-1.0, 1.0}) {
		if (!two && k < 0) continue;
		const P3 c = foot + P3{two ? k * .42 : 0, two ? 0 : -.35, height - .5};
		b.Mark(Anchor::Kind::Lamp, c);
		if (b.Far()) continue;
		b.Beam(foot + UP * (height - .1), c + UP * .34, .05, .05, {Paint, look::DARK});
		b.Cylinder(c - UP * .12, c + UP * .16, .09, .15, this->Round(6, 4, 3), {Glow, {1, .93, .72}});
		b.Cylinder(c + UP * .16, c + UP * .34, .20, .03, this->Round(6, 4, 3), {Paint, look::DARK});
	}
	b.Cylinder(foot, foot + UP * height, .07, .04, this->Round(7, 4, 3), {Paint, look::DARK});
	if (b.Near()) {
		b.Cylinder(foot, foot + UP * .55, .13, .08, 7, {Paint, look::DARK});
		if (this->Chance(.6)) for (double k : {-.28, .28}) { // Baskets with flowers.
			const P3 c = foot + P3{k, 0, height - 1.35};
			b.Beam(foot + UP * (height - .95), c + UP * .3, .03, .03, {Paint, look::DARK});
			b.Bush(c, .30);
		}
	}
}

void Halt::Bench(P3 at, bool back)
{
	if (b.Far()) return;
	for (double y : {-.2, .02}) b.Block(at + P3{-.85, y, .42}, at + P3{.85, y + .18, .48}, {Paint, TIMBER});
	if (back) for (double z : {.62, .80}) b.Block(at + P3{-.85, .24, z}, at + P3{.85, .28, z + .12}, {Paint, TIMBER});
	if (!b.Near()) return;
	for (double x : {-.7, .7}) {
		b.Block(at + P3{x - .03, -.18, 0}, at + P3{x + .03, .2, .42}, {Paint, look::DARK}, "d");
		if (back) b.Block(at + P3{x - .03, .2, 0}, at + P3{x + .03, .27, .95}, {Paint, look::DARK}, "d");
	}
	if (b.dice.Next() < .22) { // A cat sleeps here.
		const Tint fur = b.dice.Next() < .5 ? Tint{.92, .58, .28} : Tint{.35, .34, .36};
		const P3 c = at + P3{b.dice.Between(-.5, .5), -.02, .56};
		b.Ball(c, {.19, .13, .09}, 7, {Paint, fur});
		b.Ball(c + P3{.17, -.05, .04}, {.075, .07, .065}, 6, {Paint, fur});
		for (double k : {-.035, .035}) b.Cylinder(c + P3{.17 + k, -.05, .09}, c + P3{.17 + k, -.05, .135}, .022, .002, 3, {Paint, fur});
		b.Beam(c + P3{-.15, -.06, -.04}, c + P3{.05, -.15, -.05}, .04, .04, {Paint, fur * .85});
	}
}

void Halt::Planter(P3 at, double width)
{
	if (b.Far()) return;
	b.Block(at + P3{-width / 2, -.25, 0}, at + P3{width / 2, .25, .42}, {s.region == Region::Toyland ? Paint : Boards, s.region == Region::Toyland ? TOYS[this->plan.Pick(6)] : TIMBER}, "d");
	for (int i = 0; b.Near() && i < std::max(1, static_cast<int>(width / .55)); i++) b.Bush(at + P3{-width / 2 + .3 + i * .55, 0, .36}, .42);
}

/** Trolley with suitcases. */
void Halt::Luggage(P3 at)
{
	if (!b.Near()) return;
	b.Block(at + P3{-.75, -.4, .36}, at + P3{.75, .4, .44}, {Boards, TIMBER});
	for (double x : {-.5, .5}) for (double y : {-.36, .36}) b.Cylinder(at + P3{x, y - .03, .18}, at + P3{x, y + .03, .18}, .18, .18, 9, {Paint, look::DARK});
	b.Beam(at + P3{.75, 0, .4}, at + P3{1.25, 0, .95}, .05, .05, {Paint, look::DARK});
	double x = -.65;
	for (int i = 0; i < 3; i++) {
		const double w = b.dice.Between(.3, .45), h = b.dice.Between(.3, .55);
		const Tint c = b.Any(look::TIMBERS) * b.dice.Between(.9, 1.25);
		b.Block(at + P3{x, -.25, .44}, at + P3{x + w, .25, .44 + h}, {Paint, c}, "d");
		for (double y : {-.12, .08}) b.Block(at + P3{x - .01, y, .44}, at + P3{x + w + .01, y + .05, .455 + h}, {Paint, look::DARK}, "d");
		x += w + .03;
	}
}

void Halt::Crates(P3 at, int count)
{
	for (int i = 0; b.Near() && i < count; i++) {
		const double q = b.dice.Between(.26, .4);
		const P3 p = at + P3{i * .95, b.dice.Between(-.15, .15), 0};
		b.Block(p + P3{-q, -q, 0}, p + P3{q, q, 2 * q}, {Boards, s.region == Region::Toyland ? TOYS[i % 6] : b.Any(look::TIMBERS)}, "d");
		if (i % 2 == 0) b.Block(p + P3{-q * .7, -q * .8, 2 * q}, p + P3{q * .8, q * .6, 3.4 * q}, {Boards, b.Any(look::TIMBERS)}, "d");
	}
}

void Halt::Clock(P3 at, P3 out, double r)
{
	const int sides = this->Round(16, 9, 6);
	b.Cylinder(at, at + out * .12, r, r, sides, {Paint, look::DARK});
	b.Cylinder(at + out * .12, at + out * .14, r * .86, r * .86, sides, {Glow, {.99, .97, .90}});
	if (!b.Near()) return;
	const P3 u = Unit(Cross(UP, out));
	b.Beam(at + out * .16, at + out * .16 + UP * (r * .62), .05, .03, {Paint, look::DARK});
	b.Beam(at + out * .17, at + out * .17 + u * (r * .4) + UP * (r * .2), .06, .03, {Paint, look::DARK});
}

/** Roof on iron posts, with a pattern along its edges. */
void Halt::Canopy(double x0, double x1, int bays)
{
	const double step = (x1 - x0) / bays;
	const Tint roof = s.region == Region::Toyland ? TOYS[1] : s.paint, trim = look::WHITE;
	struct { double y, z; } line[] = {{2.12, 4.35}, {3.2, 4.72}, {4.3, 4.82}, {5.4, 4.72}, {6.3, 4.40}};
	for (int i = 0; i < bays; i++) {
		const double a = x0 + step * i, e = a + step;
		for (int k = 0; k < 4; k++) {
			const auto p = line[k], q = line[k + 1];
			const int stripes = s.region == Region::Toyland && !b.Far() ? 4 : 1;
			for (int j = 0; j < stripes; j++) {
				const double u = a + step * j / stripes, w = a + step * (j + 1) / stripes;
				b.Polygon({{u, p.y, p.z + .1}, {w, p.y, p.z + .1}, {w, q.y, q.z + .1}, {u, q.y, q.z + .1}}, {Paint, j % 2 == 1 ? trim : roof});
			}
			b.Polygon({{e, p.y, p.z}, {a, p.y, p.z}, {a, q.y, q.z}, {e, q.y, q.z}}, {Boards, {.98, .93, .82}});
			if (i == 0) b.Polygon({{a, q.y, q.z}, {a, p.y, p.z}, {a, p.y, p.z + .1}, {a, q.y, q.z + .1}}, {Paint, trim});
			if (i == bays - 1) b.Polygon({{e, p.y, p.z}, {e, q.y, q.z}, {e, q.y, q.z + .1}, {e, p.y, p.z + .1}}, {Paint, trim});
		}
		for (bool back : {false, true}) {
			const double y = back ? line[4].y : line[0].y, z = back ? line[4].z : line[0].z;
			const int teeth = b.Near() ? static_cast<int>(step / .42) : 1;
			for (int t = 0; t < teeth; t++) {
				const double u = a + step * t / teeth, w = a + step * (t + 1) / teeth, m = (u + w) / 2, low = z - .26;
				if (teeth == 1) {
					b.Block({u, y - .03, low}, {w, y + .03, z + .12}, {Paint, trim}, "lr");
					continue;
				}
				const Finish f{Paint, t % 2 == 0 ? trim : Tint{.93, .90, .82}};
				b.Polygon({{u, y - .03, low}, {m, y - .03, low - .14}, {w, y - .03, low}, {w, y - .03, z + .12}, {u, y - .03, z + .12}}, f);
				b.Polygon({{w, y + .03, low}, {m, y + .03, low - .14}, {u, y + .03, low}, {u, y + .03, z + .12}, {w, y + .03, z + .12}}, f);
			}
		}
		b.Mark(Anchor::Kind::Lamp, {(a + e) / 2, 3.4, 4.4});
		if (b.Near()) { // Lamps below the roof.
			b.Beam({(a + e) / 2, 3.4, 4.4}, {(a + e) / 2, 3.4, 4.75}, .03, .03, {Paint, look::DARK});
			b.Cylinder({(a + e) / 2, 3.4, 4.25}, {(a + e) / 2, 3.4, 4.32}, .13, .13, 8, {Glow, {1, .94, .76}});
			b.Cylinder({(a + e) / 2, 3.4, 4.32}, {(a + e) / 2, 3.4, 4.48}, .25, .04, 8, {Paint, s.paint});
		}
	}
	for (int i = 0; i <= bays; i++) {
		const double x = std::clamp(x0 + step * i, x0 + .15, x1 - .15), y = 4.5;
		b.Cylinder({x, y, TOP}, {x, y, 4.8}, .10, .08, this->Round(9, 5, 3), {Paint, IRON});
		if (b.Far()) continue;
		b.Cylinder({x, y, TOP}, {x, y, TOP + .5}, .18, .13, this->Round(9, 5, 3), {Paint, IRON});
		for (double k : {-1.0, 1.0}) { // Brackets, with a ring in the corner.
			b.Beam({x, y, 3.6}, {x, y + k * 1.3, 4.68}, .07, .08, {Paint, IRON});
			if (!b.Near()) continue;
			for (int j = 0; j < 8; j++) {
				auto at = [&](int n) { const double a = PI * n / 4; return P3{x, y + k * .36 + .19 * std::cos(a), 4.36 + .19 * std::sin(a)}; };
				b.Beam(at(j), at(j + 1), .04, .04, {Paint, GOLD});
			}
		}
	}
}

/** The station building, on the platform. */
void Halt::Building(double c)
{
	this->Stiff(c);
	const double length = s.size >= 3 ? 16 : s.size == 2 ? 14 : 10, x0 = c - length / 2, x1 = c + length / 2, y0 = 3.6, y1 = 6.2, eaves = TOP + 3.0, deep = y1 - y0;
	const bool toy = s.region == Region::Toyland;
	const Tint white = look::WHITE;
	const double low = this->Lowest(x0, x1, y1, y1 + .2) - .6;
	b.flowers = .55;
	b.Block({x0 - .1, y0 - .1, low}, {x1 + .1, y1 + .1, TOP + .28}, {Stone, {}}, "td");
	b.Block({x0 - .1, y0 - .1, TOP + .26}, {x1 + .1, y1 + .1, TOP + .30}, {Plaster, look::STONE}, "d");

	Opening w;
	w.arch = this->look.wall.material == Boards ? 0 : toy ? .5 : .28;
	w.trim = look::STONE;
	w.rows = 3;
	Opening door = w;
	door.door = true;
	door.leaf = this->look.door;
	door.arch = 0;
	const int bays = static_cast<int>(length / 2);
	Openings front, back;
	for (int i = 0; i < bays; i++) {
		const bool entry = i == bays / 2 || (bays > 5 && (i == 1 || i == bays - 2));
		const Openings one = entry ? Row(1, 2, TOP + .12, 1.15, 2.45, door, i * 2.0) : Row(1, 2, TOP + .95, 1.0, 1.65, w, i * 2.0);
		front = front + one;
		back = back + Row(1, 2, TOP + .95, 1.0, 1.6, w, i * 2.0);
	}
	const Openings side = Row(1, deep, TOP + .95, 1.0, 1.6, w);
	b.Body({x0, y0, TOP + .02}, {x1, y1, eaves}, this->look.wall, front, side, back, side);
	if (!b.Far()) b.Block({x0 - .12, y0 - .12, eaves - .22}, {x1 + .12, y1 + .12, eaves}, {Plaster, white});
	const double top = b.AddGable({x0, x1, y0, y1, eaves, 44, this->look.wall, this->look.roof, white, true, true, true, .35});
	b.Chimney(x0 + 1.2, (y0 + y1) / 2 + .3, eaves + .4, top + .9, this->look.wall.material == Plaster || this->look.wall.material == Boards ? BrickRed : this->look.wall.material, .6, .8, 2);
	b.Mark(Anchor::Kind::Smoke, {x0 + 1.2, (y0 + y1) / 2 + .3, top + 1.6});

	/* The middle part is higher, with its gable to the track. */
	const double m = c + (bays % 2 == 0 ? 1 : 0), wide = 2.3, up = s.size >= 2 ? eaves + 2.7 : eaves + .7;
	Openings high;
	if (s.size >= 2) high = Row(2, 2 * wide, eaves + .75, .95, 1.35, w);
	b.Body({m - wide, y0 - .25, eaves - .1}, {m + wide, y1 + .1, up}, this->look.wall, high, {}, high, {});
	if (!b.Far()) b.Block({m - wide - .1, y0 - .41, eaves - .24}, {m + wide + .1, y0 - .05, eaves + .02}, {Plaster, white});
	const double ridge = b.AddGable({m - wide, m + wide, y0 - .25, y1 + .1, up, 46, this->look.wall, this->look.roof, white, false, true, true, .4});
	if (s.size < 3) this->Clock({m, y0 - .27, up + (ridge - up) * .38}, -AWAY, .48);
	this->Board({m, y0 - .32, eaves + (s.size >= 2 ? .12 : .1)}, RIGHT, 3.4, .48, s.paint, false);
	b.Lamp({m - .95, y0, TOP + 2.0}, -AWAY);
	b.Lamp({m + .95, y0, TOP + 2.0}, -AWAY);

	if (s.size >= 3) { // Tower with four clocks.
		const double t = x1 - 1.5, r = 1.42, body = up + 4.2;
		b.Block({t - r, y0 - .15, low}, {t + r, y1 + .15, TOP + .4}, {Stone, {}}, "td");
		const double ym = (y0 + y1) / 2;
		Openings slit = Row(1, 2 * r, eaves + 1.0, .7, 1.5, w);
		b.Body({t - r, ym - r, TOP + .02}, {t + r, ym + r, body}, this->look.wall, slit + Row(1, 2 * r, TOP + .95, .9, 1.6, w), slit, slit, slit);
		for (double z : {eaves + .1, body - 1.9, body - .1}) if (!b.Far()) b.Block({t - r - .14, ym - r - .14, z}, {t + r + .14, ym + r + .14, z + .24}, {Plaster, look::STONE});
		for (P3 n : {-AWAY, RIGHT, AWAY, -RIGHT}) this->Clock(P3{t, ym, body - .95} + n * r, n, .66);
		b.Spire(t, ym, r + .4, body + .12, body + 3.0, this->look.roof);
		b.Cylinder({t, ym, body + 2.9}, {t, ym, body + 4.1}, .05, .03, this->Round(6, 4, 3), {Paint, look::DARK});
		if (!b.Far()) b.Ball({t, ym, body + 3.4}, {.14, .14, .14}, 6, {Paint, GOLD});
	}
	/* Things beside the doors. */
	if (b.Near()) {
		b.Block({x0 + .35, y0 - .36, TOP}, {x0 + .75, y0 - .02, TOP + 1.25}, {Paint, RED}, "d"); // Post box.
		b.Block({x0 + .42, y0 - .38, TOP + .92}, {x0 + .68, y0 - .35, TOP + .97}, {Paint, look::DARK});
		b.Cylinder({x0 + .55, y0 - .19, TOP + 1.25}, {x0 + .55, y0 - .19, TOP + 1.38}, .22, .08, 8, {Paint, RED});
	}
	this->Follow();
}

void Halt::Station()
{
	const double low = this->Lowest(-this->half, this->half, EDGE, BACK) - .8;
	const bool toy = s.region == Region::Toyland;
	/* The platform: a wall of brick, light stones along the edge and a white line. */
	this->Strip(EDGE + .15, BACK, low, TOP, {Paving, toy ? Tint{1, .90, .82} : PLAIN}, {this->look.wall.material == BrickBuff ? BrickBuff : BrickRed, {}}, 4);
	this->Strip(EDGE, EDGE + .7, TOP - .28, TOP + .015, {Plaster, look::STONE}, {Plaster, look::STONE}, 4);
	if (!b.Far()) this->Strip(EDGE + .74, EDGE + .86, TOP - .02, TOP + .012, {Paint, toy ? TOYS[2] : look::WHITE}, {Paint, look::WHITE}, 4);

	const double way = s.swap ? -1 : 1;
	const bool main = s.size > 0;
	if (main) this->Building(way * (this->half - 11));
	const int bays = s.size >= 2 ? 7 : s.size == 1 ? 4 : 5;
	const double shift = main ? -way * (s.size >= 2 ? 3 : 1) : 0;
	this->Canopy(shift - bays * 2.9, shift + bays * 2.9, bays);

	/* Along the back: a fence, name boards, benches, lamps and flowers. */
	const double door = way * (this->half - 11);
	const int posts = static_cast<int>(2 * this->half / 3);
	auto inside = [&](double x, double space) { return main && std::abs(x - door) < 8.2 + space; };
	for (int i = 0; !b.Far() && i < posts; i++) {
		const double x = -this->half + 2 * this->half * i / posts, e = x + 2 * this->half / posts;
		if (inside(x, 0) || inside(e, 0)) continue;
		const Finish f{Paint, look::WHITE};
		b.Block({x, BACK - .16, TOP}, {x + .1, BACK - .06, TOP + 1.05}, f, "d");
		for (double z : {.38, .86}) b.Beam({x, BACK - .11, TOP + z}, {e, BACK - .11, TOP + z}, .05, .09, f);
		if (!b.Near()) continue;
		b.Beam({x, BACK - .11, TOP + .15}, {e, BACK - .11, TOP + 1.0}, .04, .06, f);
		b.Beam({x, BACK - .11, TOP + 1.0}, {e, BACK - .11, TOP + .15}, .04, .06, f);
		if (this->plan.Next() < .22) b.Climber(this->place, {e, BACK, 0}, -RIGHT, 2.4, TOP + .9, {});
	}
	for (double x : {-this->half + 5, this->half - 5, -this->half + 14, this->half - 14}) {
		if (inside(x, 0) || std::abs(x - shift) < bays * 2.9 + 1) continue;
		this->Stiff(x);
		this->LampPost({x, 5.4, TOP}, 3.6, true);
		this->Follow();
	}
	for (double x : {-way * (this->half - 9.5), shift}) { // Name of the station.
		this->Stiff(x);
		const bool below = std::abs(x - shift) < 1;
		if (below) {
			for (double k : {-1.0, 1.0}) if (!b.Far()) b.Beam({x + k, 3.0, 3.75}, {x + k, 3.0, 4.6}, .04, .04, {Paint, look::DARK});
			this->Board({x, 3.0, 3.35}, RIGHT, 2.6, .5, s.paint, true);
		} else {
			for (double k : {-1.2, 1.2}) b.Beam({x + k, 5.7, TOP}, {x + k, 5.7, TOP + 2.2}, .09, .09, {Paint, look::WHITE});
			this->Board({x, 5.7, TOP + 1.5}, RIGHT, 2.9, .62, s.paint, true);
		}
		this->Follow();
	}
	for (int i = 0; i < bays; i++) {
		const double x = shift + (i - (bays - 1) / 2.0) * 5.8;
		const double use = this->plan.Next();
		this->Stiff(x);
		if (i % 2 == 0) this->Bench({x, 5.35, TOP}, true);
		else if (use < .4) this->Planter({x, 5.55, TOP}, 1.9);
		else if (use < .7) this->Luggage({x, 5.3, TOP});
		else if (b.Near()) { // Boards with the timetable.
			for (double k : {-.75, .75}) b.Beam({x + k, 5.6, TOP}, {x + k, 5.6, TOP + 2.0}, .07, .07, {Paint, s.paint});
			b.Block({x - .75, 5.56, TOP + .7}, {x + .75, 5.64, TOP + 1.95}, {Paint, s.paint});
			for (double k : {-.36, .36}) b.Block({x + k - .3, 5.545, TOP + .8}, {x + k + .3, 5.56, TOP + 1.85}, {Plaster, k < 0 ? look::WHITE : b.Any(look::BLOSSOMS)}, "b");
		}
		this->Follow();
	}
	this->Stiff(shift + way * bays * 2.9);
	this->Clock({shift + way * (bays * 2.9 + .02), 3.7, 3.95}, RIGHT * way, .36);
	this->Follow();
	if (b.Near()) { // Milk cans and boxes at the end, and a tree in a tub.
		const double x = -way * (this->half - 3);
		this->Stiff(x);
		for (int i = 0; i < 3; i++) b.Turned({x + i * .5, 5.6, TOP}, {{.19, 0}, {.19, .5}, {.1, .66}, {.15, .82}, {0, .84}}, 8, {Paint, STEEL});
		this->Follow();
	}
	/* Steps down at both ends. */
	for (double k : {-1.0, 1.0}) {
		if (b.Far()) break;
		for (int i = 0; i < 3; i++) b.Block({k < 0 ? -this->half - .32 * (i + 1) : this->half + .32 * i, 3.4, low}, {k < 0 ? -this->half - .32 * i : this->half + .32 * (i + 1), 5.2, TOP - .2 * (i + 1)}, {Paving, {}}, "d");
	}
}

/** Long shed over the track for engines. */
void Halt::RailDepot()
{
	constexpr double WALL = .35, OUT = 4.05, IN = OUT - WALL, EAVES = 5.5, RIDGE = 7.7;
	const double low = this->Lowest(-this->half, this->half, -OUT, OUT) - .8, step = 6;
	const int bays = std::max(2, static_cast<int>(std::lround(2 * this->half / step)));
	const bool boards = this->look.wall.material == Boards, toy = s.region == Region::Toyland;
	const Finish pier = boards || this->look.wall.material == Plaster ? Finish{Plaster, look::WHITE} : Finish{this->look.wall.material, this->look.wall.tint * .92}, inner{Plaster, {.90, .86, .78}};
	Opening w;
	w.arch = boards ? 0 : toy ? .5 : .28;
	w.dress = false;
	w.dark = true;
	w.columns = 4;
	w.rows = 4;
	w.trim = look::STONE;
	for (int i = 0; i < bays; i++) {
		const double x0 = -this->half + 2 * this->half * i / bays, x1 = -this->half + 2 * this->half * (i + 1) / bays, m = (x0 + x1) / 2, wide = x1 - x0;
		/* A track has almost no bend within one bay, but the ends must meet the next one. */
		const Openings one = Row(1, wide, 1.4, wide * .46, 2.7, w);
		b.Wall({x0, -OUT, 0}, RIGHT, wide, .3, EAVES, this->look.wall, one);
		b.Wall({x1, OUT, 0}, -RIGHT, wide, .3, EAVES, this->look.wall, one);
		for (double k : {-1.0, 1.0}) {
			const P3 a{x0, k * IN, -.4}, e{x1, k * IN, -.4}, up = UP * (EAVES + .4);
			if (k < 0) b.Polygon({e, a, a + up, e + up}, inner); else b.Polygon({a, e, e + up, a + up}, inner);
			const double y0 = k < 0 ? -OUT - .1 : IN + .05, y1 = k < 0 ? -IN - .05 : OUT + .1;
			b.Block({x0, y0, low}, {x1, y1, .32}, {Stone, {}}, "dlr");
			const P3 p{x0, k * (OUT + .55), EAVES - .02}, q{x1, k * (OUT + .55), EAVES - .02}, r{x1, 0, RIDGE + .22}, t{x0, 0, RIDGE + .22}, d = -UP * .24;
			if (k < 0) b.Polygon({p, q, r, t}, this->look.roof); else b.Polygon({q, p, t, r}, this->look.roof);
			if (k < 0) b.Polygon({q + d, p + d, t + d, r + d}, {Boards, {.95, .86, .70}}); else b.Polygon({p + d, q + d, r + d, t + d}, {Boards, {.95, .86, .70}});
			if (k < 0) b.Polygon({p + d, q + d, q, p}, {Paint, look::WHITE}); else b.Polygon({q + d, p + d, p, q}, {Paint, look::WHITE});
			if (!b.Far()) b.Block({x0 - .3, k < 0 ? -OUT - .28 : OUT, low}, {x0 + .3, k < 0 ? -OUT : OUT + .28, EAVES - .5}, pier, k < 0 ? "bd" : "fd");
		}
		/* Smoke leaves through a long opening on the ridge. */
		if (i > 0 && i < bays - 1) {
			for (double k : {-1.0, 1.0}) {
				const double y0 = k < 0 ? -.85 : .75, y1 = k < 0 ? -.75 : .85;
				b.Block({x0, y0, RIDGE - .35}, {x1, y1, RIDGE + .85}, {Boards, {.86, .80, .70}}, i == 1 || i == bays - 2 ? "d" : "dlr");
			}
			b.Polygon({{x0, -1.15, RIDGE + .85}, {x1, -1.15, RIDGE + .85}, {x1, 0, RIDGE + 1.4}, {x0, 0, RIDGE + 1.4}}, this->look.roof);
			b.Polygon({{x1, 1.15, RIDGE + .85}, {x0, 1.15, RIDGE + .85}, {x0, 0, RIDGE + 1.4}, {x1, 0, RIDGE + 1.4}}, this->look.roof);
			for (double y : {-1.15, 1.15}) if (!b.Far()) b.Beam({x0, y, RIDGE + .82}, {x1, y, RIDGE + .82}, .1, .14, {Paint, look::WHITE});
			for (double x : {x0, x1}) if ((i == 1 && x == x0) || (i == bays - 2 && x == x1)) {
				const P3 p{x, -1, RIDGE + .85}, q{x, 1, RIDGE + .85}, r{x, 0, RIDGE + 1.35};
				if (x == x1) b.Polygon({p, q, r}, {Paint, look::WHITE}); else b.Polygon({q, p, r}, {Paint, look::WHITE});
			}
			if (i % 3 == 1) b.Mark(Anchor::Kind::Smoke, {m, 0, RIDGE + 1.5});
		}
		b.Mark(Anchor::Kind::Lamp, {m, 0, EAVES - .3});
		if (b.Near()) { // Frame of the roof, and lamps.
			if (i > 0) {
				b.Beam({x0, -IN, EAVES - .1}, {x0, IN, EAVES - .1}, .16, .2, {Paint, IRON});
				b.Beam({x0, 0, EAVES - .1}, {x0, 0, RIDGE}, .12, .12, {Paint, IRON});
			}
			b.Cylinder({m, 0, EAVES - .5}, {m, 0, EAVES - .3}, .28, .05, 7, {Paint, s.paint});
		}
	}
	/* Fronts with a wide arch, and doors that stand open. */
	for (double k : {-1.0, 1.0}) {
		this->Stiff(k * this->half);
		const double x = k * this->half;
		const P3 u = k < 0 ? -AWAY : AWAY, o = P3{x + k * .02, 0, 0};
		const double door = 2.35, spring = 4.2, top = 5.0; // Half the width, and the arch.
		auto p = [&](double y, double z) { return o + u * y + UP * z; };
		auto both = [&](std::initializer_list<P3> points) { // Both sides of the wall.
			std::vector<P3> back;
			for (const P3 &q : points) back.insert(back.begin(), q - RIGHT * (k * WALL));
			b.Polygon(points, this->look.wall);
			b.Polygon(back, inner);
		};
		both({p(-OUT, low), p(-door, low), p(-door, spring), p(-OUT, spring)});
		both({p(door, low), p(OUT, low), p(OUT, spring), p(door, spring)});
		const int arc = this->Round(8, 4, 2);
		auto bow = [&](int i, double grow) { const double a = PI * i / arc; return p(-(door + grow) * std::cos(a), spring + (top - spring + grow) * std::sin(a)); };
		for (int i = 0; i < arc; i++) {
			const P3 a = bow(i, 0), e = bow(i + 1, 0);
			const double ya = Dot(a, u), ye = Dot(e, u);
			both({a, e, p(ye, EAVES), p(ya, EAVES)});
			b.Polygon({a - RIGHT * (k * WALL), e - RIGHT * (k * WALL), e, a}, {Plaster, look::STONE}); // Seen from below.
			if (!b.Far()) b.Polygon({bow(i, .02) + RIGHT * (k * .05), bow(i + 1, .02) + RIGHT * (k * .05), bow(i + 1, .34) + RIGHT * (k * .05), bow(i, .34) + RIGHT * (k * .05)}, {Plaster, look::STONE});
		}
		both({p(-OUT, spring), p(-door, spring), p(-door, EAVES), p(-OUT, EAVES)});
		both({p(door, spring), p(OUT, spring), p(OUT, EAVES), p(door, EAVES)});
		for (double q : {-door, door}) {
			const P3 a = p(q, low), e = a - RIGHT * (k * WALL), up = UP * (spring - low);
			if (q < 0) b.Polygon({a, e, e + up, a + up}, {Plaster, look::STONE}); else b.Polygon({e, a, a + up, e + up}, {Plaster, look::STONE});
			/* The leaf of the door, folded against the wall. */
			const double y0 = q < 0 ? -OUT + .1 : door + .1, y1 = q < 0 ? -door - .1 : OUT - .1;
			b.Box({y0, .06, .1}, {y1, .16, spring - .1}, {Boards, s.paint}, "b", o, u);
			if (b.Near()) for (double z : {.5, 2.0, 3.6}) b.Box({y0, .16, z}, {y1, .2, z + .16}, {Paint, look::WHITE}, "b", o, u);
		}
		both({p(-OUT, EAVES), p(OUT, EAVES), p(0, RIDGE)});
		for (double q : {-1.0, 1.0}) if (!b.Far()) b.Beam(p(q * (OUT + .55), EAVES - .08) + RIGHT * (k * .1), p(0, RIDGE + .16) + RIGHT * (k * .1), .3, .3, {Paint, look::WHITE});
		this->Clock(p(0, EAVES + .85), RIGHT * k, .55);
		b.Lamp(p(-door - .8, 4.4), RIGHT * k);
		b.Lamp(p(door + .8, 4.4), RIGHT * k);
		this->Follow();
	}
	/* Sand, coal and tools beside the walls. */
	if (b.Near()) for (int i = 0; i < 4; i++) {
		const double x = -this->half + 9 + i * 15 + b.dice.Between(-2, 2), side = i % 2 == 0 ? 1 : -1;
		this->Stiff(x);
		const double g = this->place.Ground(x, side * (OUT + .5));
		if (g < -1.2) { this->Follow(); continue; }
		for (int j = 0; j < 3; j++) b.Turned({x + j * .62, side * (OUT + .62), g}, {{.24, -.3}, {.29, .4}, {.24, .82}, {0, .82}}, 8, {Paint, j == 1 ? s.paint : IRON});
		this->Follow();
	}
}

void Halt::Waypoint()
{
	for (double k : {-1.0, 1.0}) {
		const P3 foot{0, k * 2.75, this->place.Ground(0, k * 2.75)};
		b.Cylinder(foot - UP * .6, {foot.x, foot.y, 3.2}, .08, .06, this->Round(8, 4, 3), {Paint, look::WHITE});
		this->Board({0, foot.y, 2.1}, AWAY, 1.15, .82, s.paint, true);
		if (!b.Far()) b.Ball({0, foot.y, 3.3}, {.13, .13, .13}, 6, {Paint, GOLD});
		if (b.Near()) for (int i = 0; i < 4; i++) b.Bush(foot + P3{.4 * std::cos(i * 1.6), .3 * std::sin(i * 1.6), -.05}, .34);
	}
}

void Halt::BusStop()
{
	/* The same on both sides: seen from the road, the shelter opens towards it. */
	const double PAVED = .13;
	const bool toy = s.region == Region::Toyland;
	for (double k : {-1.0, 1.0}) {
		const std::function<P3(P3)> follow = this->whole;
		auto side = [=](P3 p) { const P3 q = k < 0 ? P3{-p.x, -p.y, p.z} : p; return follow ? follow(q) : q; };
		b.bend = side;
		/* Yellow line along the kerb. */
		const int dashes = b.Far() ? 1 : std::max(4, static_cast<int>(s.length / 3));
		for (int i = 0; i < dashes; i++) {
			const double x0 = -this->half + s.length * i / dashes, x1 = x0 + s.length / dashes * (b.Far() ? 1 : .8);
			b.Polygon({{x0, 3.12, .035}, {x1, 3.12, .035}, {x1, 3.32, .035}, {x0, 3.32, .035}}, {Paint, {.98, .80, .25}});
		}
		const P3 at = side({0, 0, 0}), u = Unit(side({.5, 0, 0}) - side({-.5, 0, 0})), v = Unit(side({0, 1, 0}) - at), w = Cross(u, v);
		b.bend = [=](P3 p) { return at + u * p.x + v * p.y + w * p.z; };

		const double z = PAVED, x0 = -2.7, x1 = 2.7, y0 = 4.35, y1 = 5.8, high = z + 2.45;
		const Finish frame{Paint, toy ? TOYS[0] : s.paint};
		for (double x : {x0, 0.0, x1}) b.Beam({x, y1, z}, {x, y1, high}, .09, .09, frame);
		for (double x : {x0, x1}) b.Beam({x, y0 + .2, z}, {x, y0 + .2, high}, .09, .09, frame);
		if (!b.Far()) {
			const Tint glass{.80, .92, .94};
			b.Block({x0, y1 - .02, z + .3}, {x1, y1 + .02, high - .3}, {Paint, glass});
			for (double x : {x0, x1}) b.Block({x - .02, y0 + .7, z + .3}, {x + .02, y1, high - .3}, {Paint, glass});
			b.Block({x0, y1 - .05, z + .22}, {x1, y1 + .05, z + .32}, frame);
			b.Block({x0 + .3, y1 - .06, z + 1.0}, {x0 + 1.2, y1 - .02, z + 1.9}, {Plaster, look::BLOSSOMS[this->plan.Pick(5)]}, "b"); // Poster.
		}
		/* A small tiled roof with a wave of flowers on top: buses in this valley stop in gardens. */
		const P3 r[] = {{x0 - .3, y0 - .15, high}, {x1 + .3, y0 - .15, high}, {x1 + .3, (y0 + y1) / 2, high + .55}, {x0 - .3, (y0 + y1) / 2, high + .55}}, q[] = {{x1 + .3, y1 + .3, high}, {x0 - .3, y1 + .3, high}, r[3], r[2]};
		b.Slab(r, .1, this->look.roof.material, look::WHITE, this->look.roof.tint);
		b.Slab(q, .1, this->look.roof.material, look::WHITE, this->look.roof.tint);
		for (double x : {x0, x1}) {
			const P3 a{x, y0 + .1, high - .02}, e{x, y1 + .05, high - .02}, t{x, (y0 + y1) / 2, high + .45};
			b.Polygon({a, e, t}, frame);
			b.Polygon({e, a, t}, frame);
		}
		b.Mark(Anchor::Kind::Lamp, {0, 5.0, high - .05});
		this->Bench({-.2, 5.35, z}, true);
		/* Post with the number, a bin and a tub with flowers. */
		const double px = std::min(this->half - 1.4, 5.0);
		b.Cylinder({px, 3.95, z}, {px, 3.95, 3.2}, .05, .05, this->Round(7, 4, 3), {Paint, look::DARK});
		b.Cylinder({px - .03, 3.95, 3.35}, {px + .03, 3.95, 3.35}, .38, .38, this->Round(14, 8, 5), {Paint, {.98, .80, .25}});
		b.Cylinder({px + .03, 3.95, 3.35}, {px - .03, 3.95, 3.35}, .38, .38, this->Round(14, 8, 5), {Paint, {.98, .80, .25}});
		if (!b.Far()) this->Board({px, 3.95, 2.45}, AWAY, .72, .34, s.paint, false);
		if (b.Near()) {
			b.Block({px - .16, 3.88, 1.2}, {px + .16, 3.92, 1.85}, {Plaster, look::WHITE});
			b.Turned({3.5, 5.4, z}, {{.2, 0}, {.24, .7}, {.27, .72}, {.2, .8}, {0, .82}}, 8, {Paint, s.paint});
		}
		if (this->half > 5) this->Planter({-4.2, 5.4, z}, 1.6);
	}
	this->Follow();
}

void Halt::TruckStop()
{
	for (double k : {-1.0, 1.0}) {
		const std::function<P3(P3)> follow = this->whole;
		auto side = [=](P3 p) { const P3 q = k < 0 ? P3{-p.x, -p.y, p.z} : p; return follow ? follow(q) : q; };
		b.bend = side;
		const double y0 = 3.75, y1 = 5.95;
		const int count = b.Far() ? 2 : std::max(3, static_cast<int>(s.length / 3.5));
		double low = 0;
		for (int i = 0; i <= 4; i++) low = std::min(low, this->place.Ground(k * (-this->half + s.length * i / 4), k * y1));
		for (int i = 0; i < count; i++) {
			const double x0 = -this->half + s.length * i / count, x1 = x0 + s.length / count;
			b.Block({x0, y0, low - 1}, {x1, y1, TOP}, {Concrete, {.98, .94, .86}}, i == 0 ? "dr" : i == count - 1 ? "dl" : "dlr");
			if (b.Far()) continue;
			b.Block({x0, y0 - .06, TOP - .22}, {x0 + (x1 - x0) / 2, y0 + .02, TOP - .02}, {Paint, {.98, .80, .25}}, "b"); // Yellow and black edge.
			b.Block({x0 + (x1 - x0) / 2, y0 - .06, TOP - .22}, {x1, y0 + .02, TOP - .02}, {Paint, look::DARK}, "b");
			b.Cylinder({(x0 + x1) / 2, y0 - .02, .34}, {(x0 + x1) / 2, y0 - .16, .34}, .24, .24, this->Round(9, 5, 4), {Paint, look::DARK}); // Tyre against bumps.
		}
		const P3 at = side({0, 0, 0}), u = Unit(side({.5, 0, 0}) - side({-.5, 0, 0})), v = Unit(side({0, 1, 0}) - at), w = Cross(u, v);
		b.bend = [=](P3 p) { return at + u * p.x + v * p.y + w * p.z; };
		/* Roof on timber posts. */
		const double wide = std::min(this->half - 1, 5.5), high = 4.15;
		for (double x : {-wide + .3, 0.0, wide - .3}) {
			b.Beam({x, y1 - .3, TOP}, {x, y1 - .3, high}, .2, .2, {Boards, TIMBER});
			if (!b.Far()) b.Beam({x, y1 - .3, high - 1.2}, {x, y0 + .4, high - .05}, .13, .13, {Boards, TIMBER});
			b.Mark(Anchor::Kind::Lamp, {x, y0 + .3, high - .3});
		}
		const P3 roof[] = {{-wide, y0 - .1, high + .05}, {wide, y0 - .1, high + .05}, {wide, y1 + .3, high + .55}, {-wide, y1 + .3, high + .55}};
		b.Slab(roof, .14, Paint, look::WHITE, s.paint);
		this->Board({0, y0 - .14, high - .25}, RIGHT, 2.8, .5, s.paint, true);
		this->Crates({-wide + .8, y1 - .6, TOP}, 3);
		/* Crane that swings goods over the edge. */
		const double cx = wide - 1.4, cy = 5.2;
		b.Cylinder({cx, cy, TOP}, {cx, cy, 2.9}, .16, .12, this->Round(8, 5, 3), {Paint, IRON});
		b.Start(Motion::Swing, {cx, cy, 2.6}, UP, 9, .9);
		b.Beam({cx, cy, 2.8}, {cx, cy - 1.7, 3.5}, .12, .16, {Paint, {.98, .75, .25}});
		b.Beam({cx, cy, 1.7}, {cx, cy - 1.1, 3.2}, .08, .1, {Paint, {.98, .75, .25}});
		b.Beam({cx, cy - 1.68, 3.45}, {cx, cy - 1.68, 2.2}, .04, .04, {Paint, look::DARK});
		b.Block({cx - .25, cy - 1.93, 1.7}, {cx + .25, cy - 1.43, 2.2}, {Boards, TIMBER});
		b.Stop();
	}
	this->Follow();
}

/** Garage. The road is on the side of negative y; the origin is its middle. */
void Halt::RoadDepot()
{
	const double hx = ROAD_DEPOT_HALF_SIZE.x, hy = ROAD_DEPOT_HALF_SIZE.z, x0 = -hx + .15, x1 = hx - .15, y0 = -hy, y1 = hy - .3, high = 4.7, door = 2.6, lintel = 3.75, W = .3;
	const Finish inner{Plaster, {.84, .80, .72}};
	b.Path(this->place, -hx, hx, -hy, hy);
	b.Block({-3.0, -hy - this->place.front, -.8}, {3.0, -hy, .05}, {Paving, ASPHALT}, "db");
	Opening w;
	w.dark = true;
	w.dress = false;
	w.columns = 3;
	w.rows = 3;
	w.arch = this->look.wall.material == Boards ? 0 : .28;
	w.trim = look::STONE;
	Opening small;
	small.door = true;
	small.leaf = s.paint;
	const Openings side = Row(4, y1 - y0, 1.2, 1.7, 2.0, w);
	b.Wall({x1, y0, 0}, AWAY, y1 - y0, 0, high, this->look.wall, side);
	b.Wall({x0, y1, 0}, -AWAY, y1 - y0, 0, high, this->look.wall, side);
	b.Wall({x1, y1, 0}, -RIGHT, x1 - x0, 0, high, this->look.wall, Row(1, x1 - x0, 1.2, 3.4, 2.0, w));
	const double beside = -door - x0;
	b.Wall({x0, y0, 0}, RIGHT, beside, 0, high, this->look.wall, Row(1, beside, .16, 1.0, 2.2, small));
	b.Wall({door, y0, 0}, RIGHT, beside, 0, high, this->look.wall, Row(1, beside, 1.2, 1.1, 1.5, w));
	b.Wall({-door, y0, 0}, RIGHT, 2 * door, lintel, high, this->look.wall);
	b.Foot(this->place, x0, -door, y0, y1);
	b.Foot(this->place, door, x1, y0, y1);
	b.Block({-door, y0 + .1, -.5}, {door, y1 - .1, .06}, {Concrete, {.80, .78, .74}}, "dlrb");
	/* Inside: walls, a workbench and lamps, because the door stands open. */
	const double top = high - .05;
	b.Polygon({{x0 + W, y0 + W, 0}, {x0 + W, y1 - W, 0}, {x0 + W, y1 - W, top}, {x0 + W, y0 + W, top}}, inner);
	b.Polygon({{x1 - W, y1 - W, 0}, {x1 - W, y0 + W, 0}, {x1 - W, y0 + W, top}, {x1 - W, y1 - W, top}}, inner);
	b.Polygon({{x0 + W, y1 - W, 0}, {x1 - W, y1 - W, 0}, {x1 - W, y1 - W, top}, {x0 + W, y1 - W, top}}, inner);
	b.Polygon({{x0 + W, y0 + W, top}, {x0 + W, y1 - W, top}, {x1 - W, y1 - W, top}, {x1 - W, y0 + W, top}}, inner);
	b.Polygon({{x0 + W, y0 + W, .07}, {x1 - W, y0 + W, .07}, {x1 - W, y1 - W, .07}, {x0 + W, y1 - W, .07}}, {Concrete, {.80, .78, .74}});
	for (double k : {-1.0, 1.0}) { // Sides of the door.
		const P3 a{k * door, y0, 0}, e{k * door, y0 + W, 0}, up = UP * lintel;
		if (k < 0) b.Polygon({a, e, e + up, a + up}, {Plaster, look::STONE}); else b.Polygon({e, a, a + up, e + up}, {Plaster, look::STONE});
		const P3 f{k * door, y0 + W, 0}, g{k < 0 ? x0 + W : x1 - W, y0 + W, 0}, tall = UP * top;
		if (k < 0) b.Polygon({f, g, g + tall, f + tall}, inner); else b.Polygon({g, f, f + tall, g + tall}, inner);
	}
	b.Polygon({{-door, y0 + W, lintel}, {door, y0 + W, lintel}, {door, y0, lintel}, {-door, y0, lintel}}, {Plaster, look::STONE});
	b.Polygon({{door, y0 + W, lintel}, {-door, y0 + W, lintel}, {-door, y0 + W, top}, {door, y0 + W, top}}, inner);
	b.Mark(Anchor::Kind::Lamp, {0, 0, top - .4});
	if (b.Near()) {
		b.Block({x0 + W, y1 - 3.8, .85}, {x0 + W + .8, y1 - .8, .97}, {Boards, TIMBER});
		for (double y : {y1 - 3.7, y1 - .9}) b.Block({x0 + W + .1, y - .06, 0}, {x0 + W + .7, y + .06, .85}, {Boards, TIMBER}, "dt");
		for (int i = 0; i < 4; i++) b.Cylinder({x1 - W - .5, y1 - 1.2 - (i / 3) * 1.1, .08 + i % 3 * .26}, {x1 - W - .5, y1 - 1.2 - (i / 3) * 1.1, .32 + i % 3 * .26}, .42, .42, 10, {Paint, look::DARK}); // Tyres.
		/* The door has rolled up below the lintel. */
		for (int i = 0; i < 3; i++) b.Block({-door, y0 + .08, lintel - .17 * (i + 1)}, {door, y0 + .16 + .02 * (i % 2), lintel - .17 * i}, {Paint, s.paint * (i % 2 == 0 ? 1 : .9)});
	}
	/* A stepped front with the name of the company, and the roof behind it. */
	const double ridge = b.AddGable({x0, x1, y0 + .3, y1, high, 27, this->look.wall, this->look.roof, look::WHITE, false, false, true, .35});
	const double c = ridge - high;
	for (int i = 0; i < 3; i++) {
		const double half_wide = (x1 - x0) / 2 * (1 - i * .3), z0 = high + (c + .5) * i / 3, z1 = high + (c + .5) * (i + 1) / 3;
		b.Block({-half_wide, y0, z0}, {half_wide, y0 + .32, z1}, this->look.wall, "d");
		if (!b.Far()) b.Block({-half_wide - .08, y0 - .08, z1 - .02}, {half_wide + .08, y0 + .4, z1 + .14}, {Plaster, look::WHITE});
	}
	this->Board({0, y0 - .06, high - .72}, RIGHT, 4.6, .72, s.paint, false);
	this->Clock({0, y0, high + (c + .5) * .62}, -AWAY, .5);
	for (double k : {-1.0, 1.0}) b.Lamp({k * (door + .35), y0, 3.0}, -AWAY);
	/* Petrol pump, drums and flowers. */
	if (b.Near()) {
		const P3 p{hx - 1.0, -hy - .45, this->place.Ground(hx - 1.0, -hy - .45)};
		b.Block(p + P3{-.28, -.2, -.3}, p + P3{.28, .2, 1.35}, {Paint, RED}, "d");
		b.Block(p + P3{-.2, -.22, .85}, p + P3{.2, -.19, 1.2}, {Paint, look::WHITE});
		b.Ball(p + UP * 1.6, {.24, .12, .24}, 9, {Glow, {.99, .96, .86}});
		b.Beam(p + P3{.3, 0, 1.1}, p + P3{.42, -.1, .4}, .05, .05, {Paint, look::DARK});
	}
	for (int i = 0; b.Near() && i < 3; i++) b.Turned({x1 + .3 - .02 * i, y0 + 2 + i * .7, this->place.Ground(x1 + .3, y0 + 2)}, {{.24, -.3}, {.28, .4}, {.24, .8}, {0, .8}}, 8, {Paint, i == 1 ? s.paint : IRON});
}

} // namespace

Model BuildStop(FacilityKind kind, const StopStyle &style, uint64_t seed, const Place &place, Detail detail, std::function<P3(P3)> bend)
{
	Builder b(detail, seed);
	b.snow = place.snow;
	b.bend = std::move(bend);
	Halt halt(b, style, seed, place);
	switch (kind) {
		case FacilityKind::Station: halt.Station(); break;
		case FacilityKind::Depot: halt.RailDepot(); break;
		case FacilityKind::Waypoint: halt.Waypoint(); break;
		case FacilityKind::BusStop: halt.BusStop(); break;
		case FacilityKind::TruckStop: halt.TruckStop(); break;
		case FacilityKind::RoadDepot: halt.RoadDepot(); break;
		case FacilityKind::End: break;
	}
	return std::move(b.model);
}

/* ---- In the world. ---- */

Placed BuildStop(const World &world, const Facility &f, Tint paint, Detail detail)
{
	const Facility &first = f.main != INVALID_ID && world.Facilities().contains(f.main) ? world.Facilities().at(f.main) : f;
	const auto part = [](double v) { return static_cast<uint64_t>(static_cast<int64_t>(std::floor(v * 4))); };
	uint64_t seed = 77;
	for (uint64_t v : {part(first.pos.x), part(first.pos.z)}) seed = (seed ^ v) * 0xBF58476D1CE4E5B9ull, seed ^= seed >> 31; // All platforms look alike.

	const Land &land = world.GetLand();
	StopStyle style;
	style.paint = paint;
	style.region = land.GetClimate() == Climate::Arctic ? Region::Arctic : land.GetClimate() == Climate::Tropic ? Region::Tropic : land.GetClimate() == Climate::Toyland ? Region::Toyland : Region::Temperate;
	style.size = &first != &f ? 0 : f.places.size() >= 4 ? 3 : f.places.size() >= 2 ? 2 : 1;
	style.length = f.to - f.from;

	Placed out;
	Place place;
	const double middle = (f.from + f.to) / 2;
	const TrackSection *section = f.IsOnRoad() ? nullptr : world.GetSection(f.section);
	const Road *road = f.IsOnRoad() ? world.Roads().Get(f.road) : nullptr;
	if (section == nullptr && road == nullptr) return out;
	auto pose = [&](double at) { return section != nullptr ? section->alignment.AtDistance(at) : road->At(at); };
	const TrackPose centre = pose(middle);

	/* On the right, everything turns half around, so that the platform still is on the side of positive y. */
	const bool turned = f.kind == FacilityKind::Station && f.side > 0;
	out.origin = centre.pos;
	out.heading = centre.heading + (turned ? PI : 0);
	style.swap = turned;
	std::function<P3(P3)> bend;
	if (f.kind == FacilityKind::RoadDepot) {
		const Vec2 away = f.pos - centre.pos.Flat();
		out.origin = {f.pos.x, f.height, f.pos.z};
		out.heading = std::atan2(away.z, away.x) - PI / 2;
		place.half_x = ROAD_DEPOT_HALF_SIZE.x;
		place.half_y = ROAD_DEPOT_HALF_SIZE.z;
		place.front = std::max(.5, Length(away) - ROAD_DEPOT_HALF_SIZE.z - 3.4);
	}
	const Vec2 along = FromHeading(out.heading), left = LeftOf(along);
	if (f.kind != FacilityKind::RoadDepot) {
		bend = [=, o = out.origin](P3 p) {
			const TrackPose q = pose(std::clamp(middle + (turned ? -p.x : p.x), middle - style.length, middle + style.length));
			const Vec3 forward = q.Forward() * (turned ? -1.0 : 1.0);
			const Vec2 flat = FromHeading(q.heading + (turned ? PI : 0)), side = LeftOf(flat);
			const Vec3 up{-forward.y * flat.x, std::sqrt(std::max(0.0, 1 - forward.y * forward.y)), -forward.y * flat.z};
			const Vec3 at = q.pos + Vec3{side.x * p.y, 0, side.z * p.y} + up * p.z - o;
			return P3{Dot(at.Flat(), along), Dot(at.Flat(), left), at.y};
		};
	}
	place.ground = [&world, bend, o = out.origin, along, left](double x, double y) {
		const P3 p = bend ? bend({x, y, 0}) : P3{x, y, 0};
		return world.Ground().PeekHeightAt(o.Flat() + along * p.x + left * p.y) - o.y - p.z;
	};
	place.snow = land.GetClimate() == Climate::Arctic && out.origin.y > land.SnowLine();
	out.model = BuildStop(f.kind, style, seed, place, detail, bend);
	return out;
}

} // namespace rf::art
