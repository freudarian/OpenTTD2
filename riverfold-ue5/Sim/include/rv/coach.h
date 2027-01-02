// Riverfold: the way from a street to the coach house or garage beside a house. See Docs/roads.md.
#pragma once
#include "rv/around.h"

namespace rv {

/** Never saved: it follows from the house and from what stands around it now. */
struct CoachYard {
	uint32_t building = 0;                 ///< 0: this building has none.
	uint32_t edge = 0; double s = 0;       ///< Where its way meets the road: always at a right angle.
	int side = 1;                          ///< Of the road. 1: its left.
	Vec2 from, in;                         ///< The middle of the road there, and the direction to the back wall.
	double kerb = 0, door = 0, back = 0;   ///< Metres from there to the edge of the pavement or verge, to the front of the coach house, and to its back wall inside.
	double low = 0, high = 0;              ///< Height of the road, and of the floor.
	static constexpr double WAY = 3, INSIDE = 7.5, WIDE = 3.6, WALL = 0.25; ///< Metres: the free way, and the coach house: its depth between the walls, its width outside, and its walls.
	explicit operator bool() const { return this->building != 0; }
	Vec3 At(double metres) const           /// On the way.
	{
		const double up = std::clamp((metres - this->kerb) / std::max(0.1, this->door - this->kerb), 0.0, 1.0);
		const Vec2 p = this->from + this->in * metres;
		return {p.x, p.y, this->low + (this->high - this->low) * up};
	}
	Vec2 Middle() const { return this->from + this->in * ((this->door + this->back + WALL) / 2); } ///< Of the coach house. Its door looks along -in.
	bool Covers(Vec2 p, double room) const ///< The way and the coach house, for everything that must leave them free.
	{
		const Vec2 d = p - this->from;
		const double far = d.Dot(this->in), aside = std::abs(d.Cross(this->in));
		return far > this->kerb - room && far < this->back + WALL + room && aside < (far > this->door - room ? WIDE : WAY) / 2 + room;
	}
};
/** The one of a building, or none. Quick for most that have none. The land must be as it is now: Place::land. */
CoachYard CoachYardOf(const Place &place, const Surroundings &around, const Building &building);

} // namespace rv
