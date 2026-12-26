/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town_commands.cpp Names, single houses, whole towns, one-way roads and trees. Adapted from OpenTTD's src/town_cmd.cpp, src/road_cmd.cpp and src/tree_cmd.cpp. */

#include "road_vehicle.h"
#include "town_builder.h"
#include "world.h"

#include <algorithm>
#include <map>
#include <set>

namespace rf {

static constexpr size_t MAX_NAME = MAX_TOWN_NAME;

static constexpr const char *NAME_LENGTH = "Choose a name of 1 to 31 characters.";

/** Also false for a place that is not a number. */
static bool IsOnMap(const Terrain &terrain, Vec2 pos)
{
	return pos.x >= 0 && pos.z >= 0 && pos.x <= terrain.SizeX() && pos.z <= terrain.SizeZ();
}

CommandResult World::Run(const RenameTown &command, CompanyID)
{
	auto it = this->towns.find(command.town);
	if (it == this->towns.end()) return {"This town does not exist."};
	if (command.name.empty() || command.name.size() > MAX_NAME) return {NAME_LENGTH};
	if (std::any_of(this->towns.begin(), this->towns.end(), [&](const auto &t) { return t.first != command.town && t.second.name == command.name; })) return {"There is already a town with this name."};
	it->second.name = command.name;
	return {};
}

HouseID World::HouseAt(Vec2 pos) const
{
	for (HouseID id : this->HousesNear(pos, pos)) {
		const House &house = this->houses.at(id);
		const Vec2 rel = pos - house.pos, along = FromHeading(house.heading), half = GetHouseSpec(house.type).half_size;
		if (std::abs(Dot(rel, along)) <= half.x && std::abs(Dot(rel, LeftOf(along))) <= half.z) return id;
	}
	return INVALID_ID;
}

CommandResult World::Run(const PlaceHouse &command, CompanyID)
{
	const HousePlacing placing = this->mode == GameMode::Creative ? HousePlacing::Finished : this->settings.place_houses;
	if (placing == HousePlacing::No) return {"Companies cannot place houses in this game."};
	if (this->towns.empty()) return {"Found a town first."};
	if (command.type >= CountHouseSpecs() || GetHouseSpec(command.type).special == HouseSpec::Special::Statue) return {"This house is not possible."};
	const HouseSpec &spec = GetHouseSpec(command.type);
	const double reach = Length(spec.half_size) + 20;
	if (!(command.pos.x > reach && command.pos.z > reach && command.pos.x < this->terrain.SizeX() - reach && command.pos.z < this->terrain.SizeZ() - reach)) return {"This is too close to the edge of the map."};

	House house;
	house.type = command.type;
	house.pos = command.pos;
	house.keep = command.keep;
	house.height = this->terrain.HeightAt(command.pos);
	const HouseID old_id = command.replace ? this->HouseAt(command.pos) : INVALID_ID;
	const House old = old_id != INVALID_ID ? this->houses.at(old_id) : House{};
	const RoadNetwork::Place street = this->roads.Closest(command.pos, 60);
	if (old_id != INVALID_ID) {
		if (GetHouseSpec(old.type).special == HouseSpec::Special::Statue) return {"This statue belongs to a company."};
		/* With its front along the same street. */
		house.heading = old.heading;
		house.height = old.height;
		house.pos = old.pos + LeftOf(FromHeading(old.heading)) * (spec.half_size.z - GetHouseSpec(old.type).half_size.z);
	} else if (street.road != INVALID_ID) {
		const TrackPose pose = this->roads.Get(street.road)->At(street.at);
		house.heading = Cross(FromHeading(pose.heading), command.pos - pose.pos.Flat()) > 0 ? pose.heading : WrapAngle(pose.heading + PI);
	}
	house.town = TownNear(*this, house.pos, 1e9);

	/* The old house must not be in the way, but comes back when the new one does not fit. */
	if (old_id != INVALID_ID) this->RemoveHouse(old_id);
	auto fail = [&](const char *error) -> CommandResult {
		if (old_id != INVALID_ID) this->AddHouse(old_id, old);
		return {error};
	};
	double steepest = 0;
	const bool free = ForSamplesInBox(this->terrain, house.pos, house.heading, spec.half_size + Vec2{1, 1}, [&](int x, int z) {
		const uint32_t index = this->terrain.Index(x, z);
		steepest = std::max(steepest, std::abs(this->terrain.SampleHeight(x, z) - house.height));
		return !this->IsLocked(index) && !this->IsRiver(index);
	});
	if (!free || TownBuilder(*this, house.town).IsCovered(house.pos, Length(spec.half_size)) || this->LandOwnerNear(house.pos, Length(spec.half_size), 0) != 0) return fail("Something is in the way.");
	if (steepest > 4.5) return fail("The ground is too steep here.");

	Edit edit;
	PadPlan pad = PlanPad(*this, house.pos, house.heading, spec.half_size, house.height);
	if (pad.gap > rules::HOUSE_MAX_GAP) return fail("The ground is too steep here.");
	house.variant = static_cast<uint8_t>(this->Random());
	house.stage = placing == HousePlacing::Finished ? House::STAGES : 0;
	house.built = this->tick;
	edit.terrain = std::move(pad.terrain);
	edit.trees = TreesNear(*this, house.pos, house.heading, spec.half_size, 2.5);
	this->ApplyEdit(edit, true);
	const HouseID id = this->next_id++;
	this->AddHouse(id, house);
	this->undo_stack.clear();
	this->redo_stack.clear();
	this->revision++;
	return {{}, 0, id};
}

CommandResult World::Run(const PlaceHouses &command, CompanyID company)
{
	if (command.type >= CountHouseSpecs()) return {"This house is not possible."};
	const Vec2 half = GetHouseSpec(command.type).half_size;
	if (std::max(half.x, half.z) > scale::METRES_PER_TILE / 2) return {"This house is too big to place more than one at a time."};
	if (!IsOnMap(this->terrain, command.from) || !IsOnMap(this->terrain, command.to)) return {"This is outside the map."};
	const Vec2 low{std::min(command.from.x, command.to.x), std::min(command.from.z, command.to.z)}, high{std::max(command.from.x, command.to.x), std::max(command.from.z, command.to.z)};
	const int64_t columns = static_cast<int64_t>((high.x - low.x) / scale::METRES_PER_TILE) + 1, rows = static_cast<int64_t>((high.z - low.z) / scale::METRES_PER_TILE) + 1;
	if (columns * rows > rules::HOUSES_AT_ONCE) return {"This is too much land in one go."};
	CommandResult last{"There is no room for houses here."};
	bool any = false;
	std::set<HouseID> placed; // Do not replace what is new.
	for (int64_t z = 0; z < rows; z++) {
		for (int64_t x = 0; x < columns; x++) {
			const Vec2 pos = low + Vec2{static_cast<double>(x), static_cast<double>(z)} * scale::METRES_PER_TILE;
			if (placed.contains(this->HouseAt(pos))) continue;
			CommandResult result = this->Run(PlaceHouse{command.type, pos, command.keep, command.replace}, company);
			if (result.Succeeded()) {
				placed.insert(result.id);
				any = true;
			} else {
				last = std::move(result);
			}
		}
	}
	return any ? CommandResult{} : last;
}

CommandResult World::Run(const ExpandTown &command, CompanyID)
{
	if (this->mode != GameMode::Creative) return {"This is only possible in Creative mode."};
	if (!this->towns.contains(command.town)) return {"This town does not exist."};
	if (command.amount > 1000) return {"This is too much in one go."};
	TownBuilder(*this, command.town).Expand(command.amount);
	this->UpdateGrowthRate(this->towns.at(command.town));
	this->undo_stack.clear();
	this->redo_stack.clear();
	this->revision++;
	return {};
}

CommandResult World::Run(const DeleteTown &command, CompanyID)
{
	if (this->mode != GameMode::Creative) return {"This is only possible in Creative mode."};
	auto town = this->towns.find(command.town);
	if (town == this->towns.end()) return {"This town does not exist."};
	for (const auto &[id, f] : this->facilities) {
		if (f.town == command.town) return {"Demolish " + f.name + " first. It belongs to " + town->second.name + "."};
	}
	Edit edit;
	for (const auto &[id, road] : this->roads.Roads()) {
		if (road.town == command.town) edit.removed_roads.emplace(id, road);
	}
	if (std::string problem = this->RoadInUse(edit.removed_roads, {}); !problem.empty()) return {std::move(problem)};
	for (const auto &[id, house] : this->houses) {
		if (house.town == command.town) edit.removed_houses.emplace(id, house);
	}
	this->ApplyEdit(edit, true);
	this->DeleteSubsidiesWith({SourceKind::Town, command.town});
	this->DeleteNewsAbout(NewsLinkKind::Town, command.town);
	this->towns.erase(command.town);
	this->undo_stack.clear();
	this->redo_stack.clear();
	this->revision++;
	return {};
}

CommandResult World::Run(const SetRoadDirection &command, CompanyID company)
{
	const Road *road = this->roads.Get(command.road);
	if (road == nullptr) return {"There is no road here."};
	if (road->town != INVALID_ID) return {"This street belongs to a town."};
	if (this->HasRoadWorks(command.road)) return {"There are road works here. Wait until they are done."};
	if (road->owner != 0 && road->owner != company) return {"This road belongs to another company."};
	if (road->tram && command.one_way != 0) return {"A road with tram tracks cannot be one-way."};
	if (command.one_way < -1 || command.one_way > 1) return {"This direction is not possible."};
	Edit edit;
	edit.company = company;
	edit.removed_roads.emplace(command.road, *road);
	Road changed = *road;
	changed.one_way = command.one_way;
	for (bool reversed : {false, true}) {
		if (!changed.MayDrive(reversed) && !this->traffic.On({command.road, reversed}).empty()) return {"There is a vehicle on this road."};
	}
	edit.added_roads.emplace(command.road, std::move(changed));
	this->Commit(std::move(edit));
	return {};
}

CommandResult World::Run(const SetTramTracks &command, CompanyID company)
{
	const Road *road = this->roads.Get(command.road);
	if (road == nullptr) return {"There is no road here."};
	if (road->tram == command.tram) return {command.tram ? "This road already has tram tracks." : "This road has no tram tracks."};
	if (this->HasRoadWorks(command.road)) return {"There are road works here. Wait until they are done."};
	if (command.tram && road->one_way != 0) return {"A one-way road cannot have tram tracks."};
	if (!command.tram && road->tram_owner != 0 && road->tram_owner != company) return {"The tram tracks here belong to another company."};
	Edit edit;
	edit.company = company;
	edit.removed_roads.emplace(command.road, *road);
	Road changed = *road;
	changed.tram = command.tram;
	changed.tram_owner = command.tram ? company : CompanyID{0};
	edit.added_roads.emplace(command.road, std::move(changed));
	if (std::string problem = this->RoadInUse(edit.removed_roads, edit.added_roads); !problem.empty()) return {std::move(problem)};
	const double price = command.tram ? rules::ROAD_PER_METRE * rules::TRAM_PER_METRE_FACTOR : rules::ROAD_DEMOLITION_PER_METRE;
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(static_cast<Money>(std::llround(road->Length() * price)));
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	edit.cost = cost;
	this->Commit(std::move(edit));
	return {{}, cost, command.road};
}

void World::TouchBlock(uint32_t block)
{
	const int b = static_cast<int>(block);
	this->terrain.Touch(b % this->terrain.BlocksX() * Terrain::CHUNK_CELLS + 32, b / this->terrain.BlocksX() * Terrain::CHUNK_CELLS + 32);
}

/** Can somebody plant this kind of tree here? The rules for the sub-tropical climate are those of CmdPlantTree() in OpenTTD. */
static bool SuitsTree(const Land &land, Climate climate, uint8_t kind, Vec2 pos)
{
	if (climate == Climate::Toyland) return kind >= 10;
	if (climate != Climate::Tropic) return kind < 5;
	switch (land.ZoneAt(pos)) {
		case LandZone::Desert: return kind == 7;
		case LandZone::Rainforest: return kind == 6;
		default: return kind == 5;
	}
}

/** Plant a small tree. @return False when the block has no number left for it. */
bool World::AddTree(Vec2 pos, uint8_t kind)
{
	constexpr double BLOCK = Terrain::CHUNK_CELLS * Terrain::SPACING;
	const uint32_t block = static_cast<uint32_t>(static_cast<int>(pos.z / BLOCK) * this->terrain.BlocksX() + static_cast<int>(pos.x / BLOCK));
	TreeID id = block * 256 + static_cast<uint32_t>(this->terrain.GetBlock(block)->trees.size());
	for (; id / 256 == block && this->planted.contains(id); id++) {
		if (this->felled.erase(id) == 0) continue;
		this->planted.erase(id);
		break;
	}
	if (id / 256 != block) return false;
	PlantedTree tree;
	tree.tree = {pos, static_cast<float>(0.75 + this->RandomBelow(56) * 0.01), kind};
	this->planted.emplace(id, tree);
	this->TouchBlock(block);
	return true;
}

/** Is there room for the trunk of a tree? */
static bool IsFreeForTree(const World &world, Vec2 pos)
{
	const Terrain &ground = world.Ground();
	if (!(pos.x > 2 && pos.z > 2 && pos.x < ground.SizeX() - 2 && pos.z < ground.SizeZ() - 2)) return false;
	const uint32_t index = ground.Index(static_cast<int>(std::lround(pos.x / Terrain::SPACING)), static_cast<int>(std::lround(pos.z / Terrain::SPACING)));
	return !world.IsLocked(index) && !world.IsRiver(index) && world.FieldAt(pos) == nullptr && ground.HeightAt(pos) >= world.WaterHeight(pos) + 0.3;
}

/** Adapted from CmdPlantTree() in OpenTTD's src/tree_cmd.cpp. */
CommandResult World::Run(const PlantTrees &command, CompanyID company)
{
	constexpr double TILE = scale::METRES_PER_TILE;
	constexpr size_t MOST = 4;
	const Climate climate = this->land->Settings() != nullptr ? this->land->Settings()->climate : Climate::Temperate;
	if (command.kind != 255 && command.kind >= LAND_TREE_KINDS) return {"This kind of tree is not possible."};
	if (!IsOnMap(this->terrain, command.from) || !IsOnMap(this->terrain, command.to)) return {"This is outside the map."};
	const int x0 = static_cast<int>(std::min(command.from.x, command.to.x) / TILE), x1 = static_cast<int>(std::max(command.from.x, command.to.x) / TILE);
	const int z0 = static_cast<int>(std::min(command.from.z, command.to.z) / TILE), z1 = static_cast<int>(std::max(command.from.z, command.to.z) / TILE);
	if (static_cast<int64_t>(x1 - x0 + 1) * (z1 - z0 + 1) > rules::TREES_AT_ONCE) return {"This is too much land in one go."};
	const Money one = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(rules::TREE_PRICE);

	/* The numbers of felled trees can be used again when nothing brings those trees back. */
	this->undo_stack.clear();
	this->redo_stack.clear();
	Money cost = 0;
	int count = 0;
	bool too_expensive = false, wrong_kind = false;
	for (int z = z0; z <= z1 && !too_expensive; z++) {
		for (int x = x0; x <= x1; x++) {
			const Vec2 low{x * TILE, z * TILE};
			const Vec2 pos = low + Vec2{1 + this->RandomBelow(1000) * 0.001 * (TILE - 2), 1 + this->RandomBelow(1000) * 0.001 * (TILE - 2)};
			if (!IsFreeForTree(*this, pos)) continue;
			const uint32_t block = static_cast<uint32_t>(static_cast<int>(pos.z / (Terrain::CHUNK_CELLS * Terrain::SPACING)) * this->terrain.BlocksX() + static_cast<int>(pos.x / (Terrain::CHUNK_CELLS * Terrain::SPACING)));
			const CompanyID owner = this->LandOwnerNear(pos, 0, company);
			if (owner != 0 && owner != company) continue;

			std::vector<Tree> here;
			this->ForTreesIn(block, [&](TreeID, const Tree &t) {
				if (t.pos.x >= low.x && t.pos.z >= low.z && t.pos.x < low.x + TILE && t.pos.z < low.z + TILE) here.push_back(t);
			});
			if (here.size() >= MOST) continue;
			uint8_t kind = command.kind;
			if (!here.empty()) {
				kind = here[0].kind;
			} else if (kind == 255) {
				const LandZone zone = this->land->ZoneAt(pos);
				if (climate == Climate::Tropic) kind = zone == LandZone::Desert ? 7 : zone == LandZone::Rainforest ? 6 : 5;
				else if (climate == Climate::Toyland) kind = static_cast<uint8_t>(10 + this->RandomBelow(3));
				else if (climate == Climate::Arctic) kind = static_cast<uint8_t>(3 + this->RandomBelow(2));
				else kind = static_cast<uint8_t>(1 + this->RandomBelow(3));
			} else if (!SuitsTree(*this->land, climate, kind, pos)) {
				wrong_kind = true;
				continue;
			}
			const Money price = here.empty() ? one : 2 * one;
			if (!this->CanPay(company, cost + price)) {
				too_expensive = true;
				break;
			}

			if (!this->AddTree(pos, kind)) continue;
			cost += price;
			count++;
			if (here.empty() && this->mode != GameMode::Creative) {
				if (const TownID town = TownNear(*this, pos); town != INVALID_ID) {
					int16_t &rating = this->towns.at(town).ratings[company - 1u];
					if (rating < rating::TREE_MAXIMUM) rating = static_cast<int16_t>(std::min<int>(rating + rating::TREE_UP, rating::TREE_MAXIMUM));
				}
			}
		}
	}
	if (count == 0) return {too_expensive ? "There is not enough money for this." : wrong_kind ? "This kind of tree does not grow here." : "There is no room for trees here."};
	this->Book(company, LedgerKind::Construction, -cost);
	this->revision++;
	return {{}, cost};
}

/** Each month, young trees are a bit bigger, and woods grow. */
void World::GrowTrees()
{
	if (this->settings.trees_spread) {
		this->SpreadTrees();
		this->RegrowTrees();
	}
	uint32_t last = UINT32_MAX;
	for (auto &[id, p] : this->planted) {
		if (p.age >= PlantedTree::GROWN) continue;
		p.age++;
		if (id / 256 != last) this->TouchBlock(last = id / 256);
	}
	if (last != UINT32_MAX) this->revision++;
}

/**
 * Felled trees come back where others still stand close by and the ground is free. In OpenTTD, a tile next to a wood gets
 * new trees after a year and a half or so.
 */
void World::RegrowTrees()
{
	constexpr uint32_t MONTHS = 18;
	constexpr double CLOSE = 24;
	std::vector<TreeID> back;
	for (TreeID id : this->felled) {
		if (this->planted.contains(id) || this->RandomBelow(MONTHS) != 0) continue;
		const Vec2 pos = this->PlaceOfTree(id);
		if (!IsFreeForTree(*this, pos) || this->LandOwnerNear(pos, 0, 0) != 0) continue;
		bool close = false;
		this->ForTreesIn(id / 256, [&](TreeID, const Tree &t) { close |= Distance(t.pos, pos) < CLOSE; });
		if (close) back.push_back(id);
	}
	for (TreeID id : back) {
		this->felled.erase(id);
		this->TouchBlock(id / 256);
	}
	if (!back.empty()) this->revision++;
}

/**
 * Planted trees die, and get young ones beside them. Adapted from TileLoop_Trees() in OpenTTD's src/tree_cmd.cpp.
 * The woods of the land itself stay as they are: there, as many trees come as go.
 */
void World::SpreadTrees()
{
	constexpr double TILE = scale::METRES_PER_TILE;
	constexpr uint32_t MONTHS = 15; // Eight times the time between two visits of a tile.
	std::map<std::pair<int, int>, std::vector<TreeID>> squares;
	for (const auto &[id, p] : this->planted) {
		if (this->IsStanding(id)) squares[{static_cast<int>(p.tree.pos.x / TILE), static_cast<int>(p.tree.pos.z / TILE)}].push_back(id);
	}
	bool changed = false;
	auto seed = [&](int x, int z, uint8_t kind) {
		const Vec2 low{x * TILE, z * TILE};
		const Vec2 pos = low + Vec2{1 + this->RandomBelow(1000) * 0.001 * (TILE - 2), 1 + this->RandomBelow(1000) * 0.001 * (TILE - 2)};
		if (!IsFreeForTree(*this, pos) || this->LandOwnerNear(pos, 0, 0) != 0) return;
		if (const MapSettings *s = this->land->Settings(); !SuitsTree(*this->land, s != nullptr ? s->climate : Climate::Temperate, kind, pos)) return;
		int count = 0;
		constexpr double BLOCK = Terrain::CHUNK_CELLS * Terrain::SPACING;
		this->ForTreesIn(static_cast<uint32_t>(static_cast<int>(pos.z / BLOCK) * this->terrain.BlocksX() + static_cast<int>(pos.x / BLOCK)), [&](TreeID, const Tree &t) {
			count += t.pos.x >= low.x && t.pos.z >= low.z && t.pos.x < low.x + TILE && t.pos.z < low.z + TILE;
		});
		if (count < 4) changed |= this->AddTree(pos, kind);
	};
	for (const auto &[square, trees] : squares) {
		const PlantedTree &oldest = this->planted.at(trees[0]);
		if (oldest.age < PlantedTree::GROWN) continue;
		const uint8_t kind = oldest.tree.kind;
		const auto [x, z] = square;
		switch (this->RandomBelow(MONTHS)) {
			case 0:
				/* The last one of a square makes room for a young one. */
				this->felled.insert(trees[0]);
				if (trees.size() == 1) seed(x, z, kind);
				this->TouchBlock(trees[0] / 256);
				changed = true;
				break;

			case 1:
				if (trees.size() < 4) {
					seed(x, z, kind);
					break;
				}
				[[fallthrough]];

			case 2: {
				static constexpr int SIDES[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
				const auto &side = SIDES[this->RandomBelow(8)];
				if (x + side[0] >= 0 && z + side[1] >= 0) seed(x + side[0], z + side[1], kind);
				break;
			}

			default: break;
		}
	}
	if (changed) this->revision++;
}

/**
 * A town that somebody pays for road works closes a street here and there. Adapted from TileLoop_Road() in OpenTTD's
 * src/road_cmd.cpp, where that is a tile and not a street between two junctions.
 */
void World::TickRoadWorks()
{
	constexpr double PLACE = 14; // Room for the works.
	if (this->tick % rules::HOUSE_TICKS != 0) return;
	const size_t before = this->road_works.size();
	std::erase_if(this->road_works, [this](const auto &w) { return w.second <= this->tick; });
	bool changed = this->road_works.size() != before;
	for (const auto &[town_id, town] : this->towns) {
		if (town.road_work_months == 0) continue;
		const double reach = std::max(town.Radius(), 8.0 * scale::METRES_PER_TILE);
		for (RoadID id : this->roads.Near(town.centre - Vec2{reach, reach}, town.centre + Vec2{reach, reach})) {
			const Road &road = *this->roads.Get(id);
			const Vec2 middle = road.At(road.Length() / 2).pos.Flat();
			const bool central = std::abs(middle.x - town.centre.x) + std::abs(middle.z - town.centre.z) < 8 * scale::METRES_PER_TILE;
			if ((!central && town.ZoneAt(middle) == TownZone::Edge) || TownNear(*this, middle, 1e9) != town_id) continue;
			if (this->RandomBelow(40) >= static_cast<uint32_t>(road.Length() / scale::METRES_PER_TILE) || road.Length() < PLACE) continue;
			if (this->HasRoadWorks(id) || road.StructureAt(road.Length() / 2) != StructureType::Earth || std::abs(road.At(road.Length() / 2).grade) > 0.05) continue;
			/* Nobody may be there, or be about to come. */
			if (RoadFacilityAt(*this, id, 0, road.Length()) != INVALID_ID || !this->traffic.On({id, false}).empty() || !this->traffic.On({id, true}).empty()) continue;
			if (std::any_of(this->road_vehicles.begin(), this->road_vehicles.end(), [id](const auto &v) { return std::any_of(v.second.path.begin(), v.second.path.end(), [id](RoadLane l) { return l.road == id; }); })) continue;
			this->road_works.emplace(id, this->tick + rules::ROAD_WORKS_TICKS);
			changed = true;
		}
	}
	if (changed) this->revision++;
}

} // namespace rf
