/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file fields.cpp Fields of farms. Adapted from PlantFarmField() in src/industry_cmd.cpp and TileLoop_Clear() in src/clear_cmd.cpp of OpenTTD. */

#include "fields.h"

#include <algorithm>
#include <cmath>

#include "map_plan.h"
#include "world.h"

namespace rf {

Vec2 FarmField::Low() const
{
	Vec2 low = this->corners[0];
	for (Vec2 c : this->corners) low = {std::min(low.x, c.x), std::min(low.z, c.z)};
	return low;
}

Vec2 FarmField::High() const
{
	Vec2 high = this->corners[0];
	for (Vec2 c : this->corners) high = {std::max(high.x, c.x), std::max(high.z, c.z)};
	return high;
}

double FieldsUnder(const World &world, Vec2 pos, double heading, Vec2 half_size)
{
	constexpr double STEP = 6;
	const Vec2 along = FromHeading(heading), left = LeftOf(along);
	const int nx = std::max(1, static_cast<int>(std::ceil(2 * half_size.x / STEP))), nz = std::max(1, static_cast<int>(std::ceil(2 * half_size.z / STEP)));
	int count = 0;
	for (int j = 0; j < nz; j++) {
		for (int i = 0; i < nx; i++) {
			const Vec2 p = pos + along * (half_size.x * ((2 * i + 1.0) / nx - 1)) + left * (half_size.z * ((2 * j + 1.0) / nz - 1));
			count += world.FieldAt(p) != nullptr;
		}
	}
	return 4 * half_size.x * half_size.z * count / (nx * nz);
}

/** Call a function for places that are spread evenly over a field, until it returns false. */
template <typename Tfunc>
static bool ForPlacesOn(const Field &field, Tfunc func)
{
	constexpr int COUNT = 5;
	for (int j = 0; j < COUNT; j++) {
		for (int i = 0; i < COUNT; i++) {
			const double u = static_cast<double>(i) / (COUNT - 1), v = static_cast<double>(j) / (COUNT - 1);
			const Vec2 near = field.corners[0] + (field.corners[1] - field.corners[0]) * u, far = field.corners[3] + (field.corners[2] - field.corners[3]) * u;
			if (!func(near + (far - near) * v)) return false;
		}
	}
	return true;
}

const FarmField *World::FieldAt(Vec2 pos) const
{
	for (uint32_t i : this->field_index.Find(pos, pos)) {
		if (IsIn(this->fields[i], pos)) return &this->fields[i];
	}
	return nullptr;
}

/** Take over the fields of the land, and find them by place. */
void World::StartFields()
{
	this->fields.clear();
	for (const Field &f : this->land->Fields()) {
		FarmField field;
		static_cast<Field &>(field) = f;
		/* Not all fields change at the same moment. */
		field.age = static_cast<uint8_t>(this->fields.size() * 5 % FarmField::PERIODS);
		this->fields.push_back(field);
	}
	this->IndexFields();
}

void World::IndexFields()
{
	this->field_index = {};
	for (size_t i = 0; i < this->fields.size(); i++) {
		const FarmField &f = this->fields[i];
		if (!f.gone) this->field_index.Add(static_cast<uint32_t>(i), f.Low(), f.High());
	}
}

/** Can a farm plough this ground? Trees make way, but nothing else does. */
bool World::SuitsField(const Field &field) const
{
	constexpr double STEEPEST = 0.35;
	Vec2 low = field.corners[0], high = low;
	for (Vec2 c : field.corners) {
		low = {std::min(low.x, c.x), std::min(low.z, c.z)};
		high = {std::max(high.x, c.x), std::max(high.z, c.z)};
	}
	const double border = 8;
	if (low.x < border || low.z < border || high.x > this->terrain.SizeX() - border || high.z > this->terrain.SizeZ() - border) return false;
	for (uint32_t i : this->field_index.Find(low, high)) {
		/* Fields of one farm lie side by side in the same squares. */
		const FarmField &other = this->fields[i];
		bool apart = !IsIn(other, (field.corners[0] + field.corners[2]) * 0.5) && !IsIn(field, other.Middle());
		for (size_t k = 0; k < 4 && apart; k++) apart = !IsIn(other, field.corners[k]) && !IsIn(field, other.corners[k]) && !IsIn(other, (field.corners[k] + field.corners[(k + 1) % 4]) * 0.5);
		if (!apart) return false;
	}
	double lowest = 1e9, highest = -1e9;
	const bool dry = ForPlacesOn(field, [&](Vec2 p) {
		const uint32_t index = this->terrain.Index(static_cast<int>(std::lround(p.x / Terrain::SPACING)), static_cast<int>(std::lround(p.z / Terrain::SPACING)));
		const double height = this->terrain.HeightAt(p);
		lowest = std::min(lowest, height);
		highest = std::max(highest, height);
		return !this->IsLocked(index) && !this->IsRiver(index) && height > this->WaterHeight(p) + 0.5 && height + 2 * MapPlan::LEVEL < this->land->SnowLine() && this->land->DesertAt(p) < 0.5 && this->LandOwnerNear(p, 0, 0) == 0;
	});
	return dry && highest - lowest <= STEEPEST * Distance(field.corners[0], field.corners[2]);
}

/** Plough one of the squares around a farm, when it is free. Like PlantRandomFarmField(). */
void World::PlantField(uint32_t farm)
{
	if (this->land->Plan() == nullptr) return;
	const Industry &industry = this->industries.at(farm);
	const Climate climate = this->land->GetClimate();
	const int column = static_cast<int>(this->RandomBelow(FarmLand::SIDE)), row = static_cast<int>(this->RandomBelow(FarmLand::SIDE));
	if (column == FarmLand::REACH && row == FarmLand::REACH) return;
	Dice dice = FarmLand::DiceFor(this->land->Seed(), industry.pos);
	const FarmLand squares(dice, industry.pos, this->buildings[industry.building].heading, climate);
	FarmField field;
	static_cast<Field &>(field) = squares.FieldOn(column, row);
	if (squares.land.Reach(field.Middle()) > 1 || !this->SuitsField(field)) return;
	field.industry = farm;
	field.crop = static_cast<uint8_t>(this->RandomBelow(FarmField::CROPS));
	field.age = static_cast<uint8_t>(this->RandomBelow(FarmField::PERIODS));
	field.fence = FarmLand::PickFence(this->RandomBelow(16), climate);

	const Vec2 low = field.Low(), high = field.High();
	constexpr double SIZE = Terrain::CHUNK_CELLS * Terrain::SPACING;
	for (int z = static_cast<int>(low.z / SIZE); z <= std::min(this->terrain.ChunksZ() - 1, static_cast<int>(high.z / SIZE)); z++) {
		for (int x = static_cast<int>(low.x / SIZE); x <= std::min(this->terrain.ChunksX() - 1, static_cast<int>(high.x / SIZE)); x++) {
			const uint32_t block = static_cast<uint32_t>(z * this->terrain.BlocksX() + x);
			std::vector<TreeID> cut;
			this->ForTreesIn(block, [&](TreeID id, const Tree &tree) {
				if (IsIn(field, tree.pos)) cut.push_back(id);
			});
			this->felled.insert(cut.begin(), cut.end());
			this->TouchBlock(block);
		}
	}
	/* The first fields keep their place in the list, so only later ones can be used again. */
	size_t place = this->land->Fields().size();
	while (place < this->fields.size() && !this->fields[place].gone) place++;
	if (place == this->fields.size()) this->fields.emplace_back();
	this->fields[place] = field;
	this->field_index.Add(static_cast<uint32_t>(place), low, high);
	this->field_revision++;
	this->revision++;
}

/** The fields of a closed farm lie fallow. */
void World::LeaveFields(uint32_t farm)
{
	for (FarmField &f : this->fields) {
		if (f.industry == farm) f.industry = FarmField::NO_FARM;
	}
}

/** The crops grow, and fields without a farm or under new buildings become grass. */
void World::TickFields()
{
	for (size_t i = 0; i < this->fields.size(); i++) {
		FarmField &f = this->fields[i];
		if (f.gone || ++f.age < FarmField::PERIODS) continue;
		f.age = 0;
		this->field_revision++;
		int built = 0;
		ForPlacesOn(f, [&](Vec2 p) {
			built += this->IsLocked(this->terrain.Index(static_cast<int>(std::lround(p.x / Terrain::SPACING)), static_cast<int>(std::lround(p.z / Terrain::SPACING))));
			return true;
		});
		if ((!f.HasFarm() && f.crop >= FarmField::RIPE) || built > 12) {
			this->field_index.Remove(static_cast<uint32_t>(i), f.Low(), f.High());
			f.gone = true;
		} else {
			f.crop = static_cast<uint8_t>((f.crop + 1) % FarmField::CROPS);
		}
	}
}

} // namespace rf
