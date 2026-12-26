/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town_builder.h Decides where a town builds its next street or house. */

#ifndef RIVERFOLD_SIM_TOWN_BUILDER_H
#define RIVERFOLD_SIM_TOWN_BUILDER_H

#include "town.h"

namespace rf {

/** Call a function for each ground sample in a turned rectangle, until it returns false. */
template <typename Tfunc>
bool ForSamplesInBox(const Terrain &terrain, Vec2 pos, double heading, Vec2 half_size, Tfunc func)
{
	const Vec2 along = FromHeading(heading), across = LeftOf(along);
	const double reach_x = std::abs(along.x) * half_size.x + std::abs(across.x) * half_size.z;
	const double reach_z = std::abs(along.z) * half_size.x + std::abs(across.z) * half_size.z;
	const int x0 = std::max(0, static_cast<int>(std::ceil((pos.x - reach_x) / Terrain::SPACING))), x1 = std::min(terrain.SamplesX() - 1, static_cast<int>(std::floor((pos.x + reach_x) / Terrain::SPACING)));
	const int z0 = std::max(0, static_cast<int>(std::ceil((pos.z - reach_z) / Terrain::SPACING))), z1 = std::min(terrain.SamplesZ() - 1, static_cast<int>(std::floor((pos.z + reach_z) / Terrain::SPACING)));
	for (int z = z0; z <= z1; z++) {
		for (int x = x0; x <= x1; x++) {
			const Vec2 rel = Vec2{x * Terrain::SPACING, z * Terrain::SPACING} - pos;
			if (std::abs(Dot(rel, along)) > half_size.x || std::abs(Dot(rel, across)) > half_size.z) continue;
			if (!func(x, z)) return false;
		}
	}
	return true;
}

/** Works for one town, for a short time. */
class TownBuilder {
public:
	TownBuilder(World &world, TownID id);

	/** Build the first streets and houses. */
	bool Found(int size);
	/** Try to build one street or house, after a walk along the streets from the middle of the town. */
	bool Grow();
	/** Build something new where a building was. */
	bool Rebuild(Vec2 pos);
	bool BuildStatue(CompanyID company);
	/** Let a town grow at once. */
	void Expand(uint32_t amount);
	bool IsCovered(Vec2 pos, double reach) const;

private:
	enum class Outcome : uint8_t { NotAllowed, Failed, Built };

	World &world;
	const TownID id;
	Town &town;
	bool founding = false;
	bool may_build = false; ///< Streets, whatever the settings say.

	bool Chance(uint32_t part, uint32_t whole) { return this->Pick(whole) < part; }
	uint32_t Pick(uint32_t count);
	double Between(double low, double high);
	bool IsWinding() const { return this->town.layout == TownLayout::Winding || this->town.layout == TownLayout::Open; }
	double Spacing() const;
	bool MayFollow(const Road &road) const;
	bool BuildFirstStreet();
	bool GrowBeside(RoadID road, double at);
	bool GrowAt(RoadNodeID node, double ahead);
	bool Extend(RoadNodeID node, double ahead);
	Outcome TryStreet(const RoadEnd &start, Vec3 from, double heading, bool may_turn);
	Outcome TryTunnel(const RoadEnd &start, Vec3 from, double heading);
	Outcome TryBridge(const RoadEnd &start, Vec3 from, double heading, double water);
	bool HasRoom(const RoadEnd &start, Vec3 from, Vec2 p, double along, RoadID target) const;
	bool BuildStreet(const RoadDraft &draft);
	bool TryHouse(RoadID road, double at, int side, int type = -1, CompanyID owner = 0);
	/** A few places along a street where a building could stand. */
	struct Places {
		static constexpr std::array<double, 5> SHIFTS = {0, 4, -4, 8, -8};
		std::array<std::optional<TrackPose>, SHIFTS.size()> poses;
	};
	static Places FindPlaces(const Road &road, double at);
	bool PlaceHouse(uint8_t type, const Places &places, int side, CompanyID owner);
};

} // namespace rf

#endif /* RIVERFOLD_SIM_TOWN_BUILDER_H */
